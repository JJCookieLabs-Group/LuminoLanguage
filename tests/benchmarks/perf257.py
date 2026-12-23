"""Scoped-register, mixed-float and generic-loop parity and benchmarks."""
import argparse, json, math, os, re, statistics, subprocess, tempfile
from pathlib import Path

HEAD = 'addm //lumlan, time, rescon, math//\n#[lumlan, time, rescon, math]#.init()\n'
CASES = {
    "foreach_shadow": '''
list a:(int)=[1,2,3]
var n:(int)=100
var result:(int)=0
for(n:(int) in a):{n++ result+=n}
assert(result==9 AND n==100)
''',
    "nested_counter_shadow": '''
var i:(int)=90
var result:(int)=0
for(i:(int)=0,i<4,i++):{
    result+=i
    for(i:(int)=0,i<3,i++):{result+=i}
    result+=i
}
assert(result==24 AND i==90)
''',
    "initializer_shadow": '''
var x:(int)=10
var result:(int)=0
for(i:(int)=0,i<5,i++):{
    var x:(int)=x+i
    x++
    result+=x
}
assert(result==65 AND x==10)
''',
    "collection_shadow": '''
list a:(int)=[1,2,3]
var total:(int)=0
for(a:(int) in a):{total+=a}
assert(total==6 AND a.len()==3)
''',
    "cross_type_shadow": '''
var x:(string)="original"
var total:(int)=0
for(i:(int)=0,i<5,i++):{
    var x:(int)=i
    total+=x
}
assert(total==10 AND x=="original")
''',
    "float_local": '''
var x:(float)=10.5
var total:(float)=0.0
for(i:(int)=0,i<4,i++):{
    var x:(float)=x+i
    x+=0.5
    total+=x
}
assert(total==50.0 AND x==10.5)
''',
    "bool_local": '''
var flag:(bool)=FALSE
var result:(int)=0
for(i:(int)=0,i<4,i++):{
    var flag:(bool)=i<2
    if(flag):{result++}
    flag=NOT flag
    if(flag):{result+=2}
}
assert(result==6 AND NOT flag)
''',
    "float_division_fallback": '''
var x:(int)=9007199254740991
var f:(float)=0.0
for(i:(int)=0,i<5,i++):{f=x/3 x++}
assert(f==(9007199254740995/3) AND x==9007199254740996)
''',
    "float_ncv_partial_state": '''
var f:(float)=1e308
var count:(int)=0
var caught:(bool)=FALSE
try:{while(count<4):{f*=2.0 count++ if(f>0.0):{pass}}}except():{caught=TRUE}
assert(caught AND count==1)
''',
    "zero_division_partial_state": '''
var f:(float)=6.0
var count:(int)=0
var caught:(bool)=FALSE
try:{while(count<4):{count++ f=f/(2-count)}}except():{caught=TRUE}
assert(caught AND count==2 AND f==6.0)
''',
    "foreach_closure": '''
list a:(int)=[1,2,3]
list calls=[]
for(n:(int) in a):{calls.append(lambda():n)}
assert(calls[0]()==1 AND calls[1]()==2 AND calls[2]()==3)
''',
    "foreach_snapshot_mutation": '''
list a:(int)=[1,2,3]
var total:(int)=0
for(n:(int) in a):{total+=n a.append(n)}
assert(total==6 AND a.len()==6)
''',
    "foreach_control": '''
list a:(int)=[1,2,3,4,5]
var total:(int)=0
for(n:(int) in a):{
    if(n==2):{continue:<"for">}
    if(n==4):{break:<"for">}
    total+=n
}
assert(total==4)
''',
    "captured_outer": '''
var n:(int)=100
lumlan.defin("capture",(),return:(int)):{return n}
var total:(int)=0
list a:(int)=[1,2,3]
for(n:(int) in a):{total+=function("capture",())+n}
assert(total==306 AND n==100)
''',
}
# The first seven are intentionally eligible for typed register execution.
OPTIMIZED = set(list(CASES)[:7])
BENCH = {
    "shadow_foreach": ('''
list a:(int)=[]
for(i:(int)=0,i<200000,i++):{a.append(i)}
var x:(int)=7
var result:(int)=0
''', 'for(x:(int) in a):{result+=x}', 'assert(result==19999900000 AND x==7)', '1'),
    "mixed_float": ('''
var f:(float)=0.5
''', 'for(i:(int)=0,i<200000,i++):{f=f*0.99999+(i%97)*0.00001}', 'assert(math.fabs(f-41.57260798569886)<0.000000001)', '1'),
    "generic_foreach": ('''
list a:(int)=[]
for(i:(int)=0,i<200000,i++):{a.append(i)}
var result:(int)=0
''', 'for(n:(int) in a):{result+=n}', 'assert(result==19999900000)', '0'),
    "generic_while": ('''
var i:(int)=0
''', 'while(i<200000):{i++}', 'assert(i==200000)', '0'),
}
def run(exe, name, source, vm, root):
    path=root/(name+".lmno")
    path.write_text(HEAD+source,encoding="utf-8")
    r=subprocess.run([str(exe),str(path)], cwd=root, env=dict(os.environ,LUMINO_VM=vm),capture_output=True,text=True,timeout=60)
    if r.returncode:
        raise RuntimeError(f"{exe} {name} VM={vm}: {r.stdout} {r.stderr}")
    return r.stdout
def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("candidate",type=Path)
    parser.add_argument("--baseline",type=Path)
    args=parser.parse_args()
    candidate=args.candidate.resolve()
    with tempfile.TemporaryDirectory() as tmp:
        root=Path(tmp)
        for name,src in CASES.items():
            for vm in ("1","0"):
                out=run(candidate,name,src+'\nlumlan.cprint("RESULT ",rescon.vm_loops()," ",rescon.lvm_generic_loops(),"\\n")',vm,root)
                counts=re.search(r"RESULT (\d+) (\d+)",out)
                assert counts,(name,out)
                if vm=="1" and name in OPTIMIZED:
                    assert int(counts[1])>=1 and int(counts[2])==0,(name,out)
            print("PASS",name,flush=True)
        for name,(setup,body,verify,vm) in BENCH.items():
            src=setup+'''
var before_opt:(int)=rescon.vm_loops()
var before_gen:(int)=rescon.lvm_generic_loops()
var start:(float)=time.start()
'''+body+'''
var elapsed:(float)=time.end(start)
'''+verify+'''
lumlan.cprint("BENCH ",elapsed," ",rescon.vm_loops()-before_opt," ",rescon.lvm_generic_loops()-before_gen,"\\n")
'''
            records={}
            for label,exe in [("2.5.6",args.baseline),("2.5.7",candidate)]:
                if exe is None:continue
                samples=[]; counts=None
                for _ in range(7):
                    out=run(exe.resolve(),name,src,vm,root)
                    m=re.search(r"BENCH ([\d.eE+-]+) (\d+) (\d+)",out)
                    assert m,(name,out)
                    samples.append(float(m[1]));counts=[int(m[2]),int(m[3])]
                records[label]={"median_s":statistics.median(samples),"optimized":counts[0],"generic":counts[1],"samples_s":samples}
            if name in ("shadow_foreach","mixed_float"):
                assert records["2.5.7"]["optimized"]==1 and records["2.5.7"]["generic"]==0,records
            print("PERF257",json.dumps({"name":name,**records}),flush=True)
        print("PERF257_COMPLETE",flush=True)
if __name__=="__main__":main()
