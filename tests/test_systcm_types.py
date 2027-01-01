"""Fixed-width conversions, lifetime/bounds and VM/LMC parity."""
import os, subprocess, sys, tempfile
from pathlib import Path
exe=Path(sys.argv[1]).resolve()
header='addm //systcm,Console//\n#[systcm,Console]#.init()\n'
body=[]
for bits in (8,16,32,64):
    for sign in ('int','uint'):
        t=sign+str(bits); lo=-(1<<(bits-1)) if sign=='int' else 0; hi=(1<<(bits-(sign=='int')))-1
        body += [f'var a{t}:(systcm.{t})={lo}', f'var b{t}:(systcm.{t})={hi}',
                 f'assert(a{t}==systcm.min(systcm.{t}) AND b{t}==systcm.max(systcm.{t}))',
                 f'assert(systcm.sizeof(systcm.{t})=={bits//8} AND systcm.alignof(systcm.{t})=={bits//8})',
                 f'assert(systcm.{t}({hi})=={hi})', f'assert(systcm.cast(systcm.{t},{lo})=={lo})',
                 f'assert(systcm.wrap(systcm.{t},{hi+1})=={lo})',
                 f'assert(systcm.wrap(systcm.{t},{lo-1})=={hi})',
                 f'caught=FALSE\ntry:{{b{t}++}}except():{{caught=TRUE}}\nassert(caught AND b{t}=={hi})',
                 f'caught=FALSE\ntry:{{a{t}={lo-1}}}except():{{caught=TRUE}}\nassert(caught AND a{t}=={lo})',
                 f'var p{t}:(systcm.ptr(systcm.{t}))=systcm.alloc(systcm.{t},2)',
                 f'p{t}[0]={lo}\np{t}[1]={hi}\nassert(p{t}[0]=={lo} AND p{t}[1]=={hi})',
                 f'assert(systcm.memSize(p{t})=={bits//4})',
                 f'caught=FALSE\ntry:{{p{t}[1]={hi+1}}}except():{{caught=TRUE}}\nassert(caught AND p{t}[1]=={hi})',
                 f'systcm.free(p{t})']
body.extend(['''var legacy:(int)=42
var f:(systcm.float32)=16777217
var d:(systcm.float64)=16777217
assert(f==16777216 AND d==16777217)
assert(systcm.float32(18446745173221179393)==18446746272732807168)
caught=FALSE
try:{systcm.float32(2**128)}except():{caught=TRUE}
assert(caught)
caught=FALSE
try:{systcm.float64(2**1024)}except():{caught=TRUE}
assert(caught)

assert(systcm.sizeof(systcm.float32)==4 AND systcm.alignof(systcm.float64)==8)
assert(systcm.min(systcm.float32)<0 AND systcm.max(systcm.float64)>1e300)
var fp:(systcm.ptr(systcm.float32))=systcm.alloc(systcm.float32,2)
fp[0]=1.25
fp[1]=16777217
assert(fp[0]==1.25 AND fp[1]==16777216)
caught=FALSE
try:{fp[0]=1e39}except():{caught=TRUE}
assert(caught AND fp[0]==1.25)
systcm.free(fp)
var dp:(systcm.ptr(systcm.float64))=systcm.alloc(systcm.float64,1)
dp[0]=-17.5
assert(dp[0]==-17.5)
systcm.free(dp)
var raw_before:(int)=systcm.malloc(1)
var p:(systcm.ptr(systcm.int32))=systcm.alloc(systcm.int32,2)
caught=FALSE
try:{systcm.load8(raw_before+1)}except():{caught=TRUE}
assert(caught)
systcm.free(raw_before)
var q:(any)=p
p[0]=42
p[1]=-5
assert(q[0]==42)
function readTyped(p:(systcm.ptr(systcm.int32));return:(systcm.int32)):{return p[0]}
assert(readTyped(q)==42)
p[0]+=1
assert(readTyped(p)==43)
p[0]--
assert(q[0]==42)
caught=FALSE
try:{p[-1]=0}except():{caught=TRUE}
assert(caught)
caught=FALSE
try:{var invalid:(any)=p[2]}except():{caught=TRUE}
assert(caught)
caught=FALSE
try:{p[0]=2147483648}except():{caught=TRUE}
assert(caught AND p[0]==42)
caught=FALSE
try:{var another:(systcm.ptr(systcm.uint32))=p}except():{caught=TRUE}
assert(caught)
caught=FALSE
try:{var wrong:(any)=systcm.load32(p)}except():{caught=TRUE}
assert(caught)
var r:(systcm.ptr(systcm.int32))=systcm.reallocTyped(p,4)
assert(r[0]==42 AND r[1]==-5 AND r[2]==0 AND r[3]==0)
caught=FALSE
try:{var stale:(any)=q[0]}except():{caught=TRUE}
assert(caught)
systcm.free(r)
caught=FALSE
try:{r[0]=100}except():{caught=TRUE}
assert(caught)
caught=FALSE
try:{systcm.free(r)}except():{caught=TRUE}
assert(caught)
caught=FALSE
try:{var bad:(any)=systcm.alloc(systcm.int64,2097153)}except():{caught=TRUE}
assert(caught)
var raw:(int)=systcm.alloc(8)
systcm.store64(raw,42)
assert(systcm.load64(raw)==42)
systcm.free(raw)
assert(systcm.memStats()["allocated"]==0)
function small_value(n:(systcm.uint8);return:(systcm.uint8)):{return n+1}
assert(small_value(254)==255)
caught=FALSE
try:{small_value(255)}except():{caught=TRUE}
assert(caught)
caught=FALSE
try:{small_value(256)}except():{caught=TRUE}
assert(caught)
list typed:(systcm.uint8)=[0,255]
caught=FALSE
try:{typed.append(256)}except():{caught=TRUE}
assert(caught AND typed.len()==2)
caught=FALSE
try:{var invalid:(systcm.uint8)=1.5}except():{caught=TRUE}
assert(caught)
var big:(int)=18446744073709551616
assert(big+1==18446744073709551617)
Console.println("typed-systcm: OK")'''])
source=header+'var caught:(bool)=FALSE\n'+'\n'.join(body)+'\n'
with tempfile.TemporaryDirectory() as td:
    root=Path(td); p=root/'typed.lmno';p.write_text(source,encoding='utf-8'); padded=root/'padded.lmno';padded.write_text('^'+'x'*70000+'^\n'+source,encoding='utf-8')
    def run(args,env):
        return subprocess.run([str(exe),*map(str,args)], cwd=root,env=env,capture_output=True,encoding='utf-8',errors='replace',timeout=120)
    results=0
    for vm,local in [('0','0'),('1','1'),('1','0')]:
        env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM=vm,LUMINO_LVM_LOCAL=local,LUMINO_CACHE_DIR=str(root/'cache'))
        for path,flags in [(p,[]),(p,['--disk-cache']),(p,['--progressive-run']),(p,['--low-memory']),(p,['--disk-cache','--low-memory']),(p,['--progressive-run','--low-memory']),(padded,[])]:
            q=run([path,*flags],env);assert q.returncode==0 and q.stdout.strip()=='typed-systcm: OK',(vm,local,flags,q.stdout,q.stderr);results+=1
        for fmt in ('1','2'):
            out=root/('typed'+vm+local+fmt+'.lmc');q=run(['--compile',p,'--format',fmt,'-o',out],env);assert q.returncode==0,(q.stdout,q.stderr)
            q=run([out],env);assert q.returncode==0 and q.stdout.strip()=='typed-systcm: OK',(fmt,vm,local,q.stdout,q.stderr);results+=1
    # Exact same test suite using the new wildcard syntax and bare type names.
    wildcard=source.replace('addm //systcm,Console//','addm //systcm,Console// as #default#').replace('systcm.','').replace('Console.','')
    p.write_text(wildcard,encoding='utf-8')
    for vm,local in [('0','0'),('1','1'),('1','0')]:
        env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM=vm,LUMINO_LVM_LOCAL=local,LUMINO_CACHE_DIR=str(root/'cache'))
        for flags in ([],['--disk-cache'],['--progressive-run'],['--low-memory'],['--disk-cache','--low-memory'],['--progressive-run','--low-memory']):
            q=run([p,*flags],env);assert q.returncode==0 and q.stdout.strip()=='typed-systcm: OK',(flags,q.stdout,q.stderr);results+=1
        out=root/('typed-default'+vm+local+'.lmc');q=run(['--compile',p,'-o',out],env);assert q.returncode==0,q.stderr
        q=run([out],env);assert q.returncode==0 and q.stdout.strip()=='typed-systcm: OK',(q.stdout,q.stderr);results+=1
    p.write_text(header+'var x:(systcm.uint8)=256\n',encoding='utf-8');q=run([p],env);assert q.returncode and 'OverflowError: 256 exceeds the range of uint8' in q.stderr,q.stderr
    print('FIXED_SYSTCM_ORACLE_OK',results)
