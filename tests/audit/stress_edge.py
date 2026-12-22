"""Rare-input stress tests: bounded subprocesses; no modification of runtime."""
import os,sys,json,subprocess,tempfile,statistics,time
from pathlib import Path
exe=Path(sys.argv[1]).resolve()
head="addm //lumlan, time, math, rescon//\n#[lumlan, time, math, rescon]#.init()\n"
tests=[]
def timed(name,setup,body,checks,n):
    tests.append((name,head+setup+"\nvar start:(float)=time.start()\n"+body+"\nvar elapsed:(float)=time.end(start)\n"+checks+'\nlumlan.cprint(elapsed,"\\n")\n',n,True))
def test(name,source,expect="OK"):
    tests.append((name,head+source+'\nlumlan.cprint("OK\\n")\n',0,False))
N=3000
for label,base in [("small","0"),("wide_colliding","2**150")]:
    setup=f"dict d={{}}\nvar base:(int)={base}\n"
    body=f"for(i:(int)=0,i<{N},i++):{{d[base+i]=i}}\nvar sum:(int)=0\nfor(i:(int)=0,i<{N},i++):{{sum+=d[base+i]}}"
    timed("dict_"+label,setup, body,f"assert(sum=={N*(N-1)//2} AND d.len()=={N})",2*N)
    setup=f"set s:(int)\nvar base:(int)={base}\nvar hits:(int)=0"
    body=f"for(i:(int)=0,i<{N},i++):{{s.add(base+i)}}\nfor(i:(int)=0,i<{N},i++):{{if(base+i in s):{{hits++}}}}"
    timed("set_"+label,setup,body,f"assert(hits=={N} AND s.len()=={N})",2*N)
# Hash collisions around a double precision ULP: compare two ranges of equally wide integers.
for label,spacing in [("distinct_hash","2**100"),("same_hash","1")]:
    setup=f"dict d={{}}\nvar base:(int)=2**150\nvar stride:(int)={spacing}"
    body=f"for(i:(int)=0,i<{N},i++):{{d[base+i*stride]=i}}\nvar sum:(int)=0\nfor(i:(int)=0,i<{N},i++):{{sum+=d[base+i*stride]}}"
    timed("dict_wide_"+label,setup,body,f"assert(sum=={N*(N-1)//2} AND d.len()=={N})",2*N)
word="é"*8192
setup=f'var word:(string)="{word}"\nvar hits:(int)=0'
timed("unicode_stable_index",setup,'for(i:(int)=0,i<1000,i++):{if(word[-1]=="é"):{hits++}}',"assert(hits==1000)",1000)
timed("unicode_reassigned_index",setup,'for(i:(int)=0,i<1000,i++):{word="'+word+'" if(word[-1]=="é"):{hits++}}',"assert(hits==1000)",1000)
timed("unicode_stable_len",setup,'for(i:(int)=0,i<1000,i++):{hits+=word.len()}',"assert(hits==8192000)",1000)
timed("unicode_reassigned_len",setup,'for(i:(int)=0,i<1000,i++):{word="'+word+'" hits+=word.len()}',"assert(hits==8192000)",1000)
timed("unicode_one_char_slice",setup,'for(i:(int)=0,i<1000,i++):{if(word[8191:8192]=="é"):{hits++}}',"assert(hits==1000)",1000)
timed("ascii_one_char_slice",'var word:(string)="'+("a"*8192)+'"\nvar hits:(int)=0','for(i:(int)=0,i<1000,i++):{if(word[8191:8192]=="a"):{hits++}}',"assert(hits==1000)",1000)
setup="list a:(int)=[]\nfor(i:(int)=0,i<100,i++):{a.append(i)}\nvar sum:(int)=0"
timed("nested_foreach",setup,"for(i:(int)=0,i<1000,i++):{for(x:(int) in a):{sum+=x}}","assert(sum==4950000)",100000)
timed("nested_index",setup,"for(i:(int)=0,i<1000,i++):{for(j:(int)=0,j<100,j++):{sum+=a[j]}}","assert(sum==4950000)",100000)
timed("wide_multiplication","var a:(int)=2**4096+1\nvar b:(int)=2**4096-1\nvar x:(int)=0","for(i:(int)=0,i<1000,i++):{x=a*b}","assert(x==2**8192-1)",1000)
for depth in [5000,20000]:
    test(f"recursion_{depth}",f'lumlan.defin("deep",(n:(int)),int):{{if(n==0):{{return 0}} return 1+function("deep",(n-1,))}}\nassert(function("deep",({depth},))=={depth})')
# Non-tail recursion with non-scalar return cannot use the compact integer trampoline.
for depth in [300,1500,5000]:
    test(f"recursive_string_{depth}",f'lumlan.defin("deep",(n:(int)),string):{{if(n==0):{{return ""}} return function("deep",(n-1,))+"x"}}\nvar s:(string)=function("deep",({depth},))\nassert(s.len()=={depth})')
for depth in [300,1500]:
    test(f"parser_parentheses_{depth}","assert("+"("*depth+"1"+")"*depth+"==1)")
# Invalid UTF-16 and exact collection invariants already tested by edge_audit.
def run(path,mode):
    env=dict(os.environ,LUMINO_VM=mode,LUMINO_CLVS="1")
    try:
        p=subprocess.run([str(exe),str(path)],cwd=path.parent,env=env,capture_output=True,encoding="utf-8",errors="replace",timeout=8)
        return {"rc":p.returncode,"out":p.stdout.strip()[:500],"err":p.stderr.strip()[:500]}
    except subprocess.TimeoutExpired:return {"rc":"TIMEOUT","out":"","err":""}
failures=0
with tempfile.TemporaryDirectory() as work:
    for name,src,n,timing in tests:
        path=Path(work)/(name+".lmno")
        path.write_text(src,encoding="utf-8")
        modes={}
        for mode in ("1","0"):
            results=[run(path,mode) for _ in range(3 if timing else 1)]
            for r in results:
                controlled=(not timing and name.startswith(("recursion_","recursive_string_")) and r["rc"]==1 and "Recursion limit exceeded" in (r["err"]+r["out"]))
                if r["rc"]!=0 and not controlled:failures+=1
            if timing and all(r["rc"]==0 for r in results):
                try:modes[mode]={"median_s":statistics.median(float(r["out"]) for r in results)}
                except ValueError:modes[mode]={"results":results}
            else:modes[mode]={"results":results}
        print("STRESS "+json.dumps(dict(name=name,operations=n,timing=timing,modes=modes)),flush=True)
print("STRESS_COMPLETE "+str(len(tests)),flush=True)

if failures:sys.exit(1)
