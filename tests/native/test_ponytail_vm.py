"""Differential checks for shared register execution and scalar Generic frames."""
import os
import random
import subprocess
import sys
import tempfile
from pathlib import Path

candidate, baseline = (Path(arg).resolve() for arg in sys.argv[1:3])
source = '''addm //Console,rescon//
#[Console,rescon]#.init()
var outer:(int)=11
function transform(n:(int),m:(int);return:(int)):{
    var x:(int)=n*17+m*3
    var y:(int)=x
    if(x%3==0 AND m!=0):{
        var x:(int)=x+m
        y=x*5+outer
    }
    else (if(x%5==1 OR m<0)):{y=x-outer}
    else ():{y=x*2+outer}
    return y
}
function recur(n:(int);return:(int)):{
    var t:(int)=n
    if(t<=0):{return 0}
    return recur(n-1)+t*t
}
function identity(n:(any);return:(any)):{var x:(any)=n return x}
function logical(n:(any);return:(bool)):{var x:(any)=n return NOT x}
function shadow(n:(int);return:(int)):{var outer:(int)=outer+n return outer}
function fallback(n:(int),m:(int).default(n+7);return:(int)):{var x:(int)=m return x*2}
function compare_big(n:(int);return:(bool)):{var x:(int)=n+1 return x>n}
function store(n:(int);return:(int)):{var x:(int)=n x+=9 return x}
function list_alias(n:(lst);return:(lst)):{var x:(lst)=n return x}
var old:(int)=outer
list original:(int)=[3,1,2]
var alias:(lst)=list_alias(original)
alias.sort()
assert(original==[1,2,3])
assert(alias.pop()==3 AND original==[1,2])
assert(identity(original)==[1,2])
assert(shadow(4)==15 AND outer==11 AND old==11)
assert(fallback(3)==20 AND fallback(3,4)==8 AND compare_big(9223372036854775807))
assert(logical(0) AND NOT logical(-2) AND logical("") AND NOT logical("é"))
assert(logical([]) AND NOT logical([1]) AND logical({}) AND NOT logical({1:2}))
assert(logical(VOID) AND NOT logical(TRUE))
assert(1==1.0 AND NOT (9007199254740993==9007199254740992.0))
assert([1,9223372036854775808]==[1.0,9223372036854775808])
assert({1:[2,3]}=={1.0:[2.0,3.0]} AND NOT ([1,2]==(1,2)))
list cycle1:(any)=[]
list cycle2:(any)=[]
cycle1.append(cycle1)
cycle2.append(cycle2)
assert(cycle1==cycle2)
var before:(int)=9223372036854775806
var result:(int)=before
result=store(result)
assert(result==9223372036854775815 AND before==9223372036854775806)
rescon.gc_collect()
'''
rng=random.Random(27464)
out=[]
expected=[]
for _ in range(160):
    n=rng.randrange(-(1<<92),1<<92);m=rng.randrange(-1000,1000);x=n*17+m*3
    y=(x+m)*5+11 if x%3==0 and m!=0 else x-11 if x%5==1 or m<0 else x*2+11
    out.append(f"Console.println(transform({n},{m}))");expected.append(str(y))
    k=rng.randrange(0,30)
    out.append(f"Console.println(recur({k}))");expected.append(str(sum(j*j for j in range(1,k+1))))
errors={
    "badarg": 'function f(n:(int);return:(int)):{var t:(int)=n return t}\nvar t:(int)=0\nt=f("bad")\n',
    "badret": 'function f(n:(int);return:(lst)):{var t:(int)=n return t}\nvar t:(any)=VOID\nt=f(2)\n',
    "baddiv": 'function f(n:(int);return:(int)):{var t:(int)=n return 3/%t}\nvar t:(int)=0\nt=f(0)\n',
    "const": 'function f(n:(int);return:(int)):{const t:(int)=n t++ return t}\nvar result:(int)=0\nresult=f(2)\n',
    "unset": 'function f(n:(int);return:(int)):{var t:(int) return t+n}\nvar t:(int)=0\nt=f(0)\n',
}
def run(exe,path,mode):
    env=dict(os.environ,LUMINO_LEGACY="0",LUMINO_VM=mode[0],LUMINO_LVM_LOCAL=mode[1],LUMINO_CLVS=mode[2])
    r=subprocess.run([str(exe),str(path)],env=env,capture_output=True,encoding="utf-8",timeout=90)
    return r.returncode,r.stdout,r.stderr
modes=[("0","1","1"),("1","1","1"),("0","0","0"),("1","0","1")]
with tempfile.TemporaryDirectory() as td:
    d=Path(td);p=d/"scalar.lmno";p.write_text(source+"\n".join(out)+"\n",encoding="utf8")
    oracle=(0,"\n".join(expected)+"\n","")
    for mode in modes:
        for exe in (baseline,candidate):
            got=run(exe,p,mode)
            assert got==oracle,(exe,mode,got[0],got[1][-120:],got[2][-300:])
        for name,src in errors.items():
            f=d/(name+".lmno");f.write_text(src,encoding="utf8")
            b=run(baseline,f,mode);c=run(candidate,f,mode)
            assert b[0]!=0 and b==c,(name,mode,b,c)
    for fmt in ("1","2"):
        lmc=d/f"scalar-{fmt}.lmc"
        subprocess.run([str(candidate),"--compile",str(p),"--format",fmt,"-o",str(lmc)],check=True,timeout=90)
        for mode in modes:
            assert run(candidate,lmc,mode)==oracle,(fmt,mode)
print("PONYTAIL_VM_OK",len(expected)*(2*len(modes)+2*len(modes)),len(errors)*len(modes))
