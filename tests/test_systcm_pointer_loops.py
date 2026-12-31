"""Differential checked pointer-loop fast path, including partial effects and wide reads."""
import os,random,subprocess,sys,tempfile
from pathlib import Path
exe=Path(sys.argv[1]).resolve();rng=random.Random(265);base=Path(sys.argv[2]).resolve() if len(sys.argv)>2 else None
prefix='addm //Console,systcm,rescon//\n#[Console,systcm,rescon]#.init()\n'
fixtures=[]
for t,signed,bits in [('int8',True,8),('uint8',False,8),('int16',True,16),('uint16',False,16),('int32',True,32),('uint32',False,32),('int64',True,64),('uint64',False,64)]:
    lo=-(1<<(bits-1)) if signed else 0;hi=(1<<(bits-(1 if signed else 0)))-1;n=min(1234,hi-lo+1);start=rng.randrange(lo,hi-n+2);expected=n*start+n*(n-1)//2
    # Force unsigned wide reads plus a wide sum.
    if t=='uint64':start=2**63+123;expected=n*start+n*(n-1)//2
    script=f'''var data:(systcm.ptr(systcm.{t}))=systcm.alloc(systcm.{t},{n})
var alias:(any)=data
var sum:(int)=0
for(var i:(int)=0,i<{n},i++):{{data[i]={start}+i}}
for(var i:(int)=0,i<{n},i++):{{sum+=alias[i]}}
assert(sum=={expected})
Console.println(sum,":",rescon.vm_loops())
systcm.free(data)
''';fixtures.append((t,script,str(expected),True))
fixtures.append(('negative-index', '''var p:(systcm.ptr(systcm.int32))=systcm.alloc(systcm.int32,3)
var stage:(int)=0
try:{for(var i:(int)=0,i<4,i++):{p[i-1]=i stage++}}except():{pass}
assert(stage==0 AND p[0]==0)
Console.println(stage,":",p[0])
systcm.free(p)
''','0:0',False))
fixtures.append(('partial-bounds', '''var p:(systcm.ptr(systcm.int32))=systcm.alloc(systcm.int32,2)
var stage:(int)=0
try:{for(var i:(int)=0,i<3,i++):{p[i]=i+10 stage++}}except():{pass}
assert(stage==2 AND p[0]==10 AND p[1]==11)
Console.println(stage,":",p[1])
systcm.free(p)
''','2:11',False))
fixtures.append(('partial-overflow', '''var p:(systcm.ptr(systcm.uint8))=systcm.alloc(systcm.uint8,3)
var stage:(int)=0
try:{for(var i:(int)=0,i<3,i++):{p[i]=254+i stage++}}except():{pass}
assert(stage==2 AND p[0]==254 AND p[1]==255 AND p[2]==0)
Console.println(stage,":",p[1])
systcm.free(p)
''','2:255',False))
fixtures.append(('freed-capability', '''var p:(systcm.ptr(systcm.int32))=systcm.alloc(systcm.int32,2)
var alias:(any)=p
systcm.free(p)
var stage:(int)=0
try:{for(var i:(int)=0,i<2,i++):{stage+=alias[i]}}except():{pass}
assert(stage==0)
Console.println(stage)
''','0',False))
fixtures.append(('float-fallback', '''var p:(systcm.ptr(systcm.float32))=systcm.alloc(systcm.float32,3)
var sum:(float)=0
for(var i:(int)=0,i<3,i++):{p[i]=i+0.5}
for(var i:(int)=0,i<3,i++):{sum+=p[i]}
assert(sum==4.5)
Console.println(sum)
systcm.free(p)
''','4.5',False))
count=0
with tempfile.TemporaryDirectory() as td:
    root=Path(td)
    for name,src,expected,opt in fixtures:
        p=root/(name+'.lmno');p.write_text(prefix+src,encoding='utf-8')
        versions=[p]
        for fmt in ('1','2'):
            output=root/(name+'-'+fmt+'.lmc');q=subprocess.run([str(exe),'--compile',str(p),'--format',fmt,'-o',str(output)],env=dict(os.environ,LUMINO_LEGACY='0'),capture_output=True,timeout=30);assert q.returncode==0,(name,q.stderr);versions.append(output)
        for vm,local in [('0','0'),('1','0'),('1','1')]:
            env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM=vm,LUMINO_LVM_LOCAL=local)
            def run(engine,path):
                q=subprocess.run([str(engine),str(path)],env=env,capture_output=True,encoding='utf-8',errors='replace',timeout=30);assert q.returncode==0,(name,vm,local,q.stdout,q.stderr)
                result=q.stdout.strip()
                if opt:
                    value,loops=result.rsplit(':',1);assert value==expected,(name,result);return value,int(loops)
                assert result==expected,(name,result);return result,0
            for path in versions:
                value,loops=run(exe,path)
                if opt and vm=='1':assert loops>=2,(name,vm,local,path,loops)
                if opt and vm=='0':assert loops==0,(name,vm,local,path,loops)
                if base:assert run(base,path)[0]==value
                count+=1
print('TYPED_POINTER_LOOP_ORACLE_OK',count)
