"""Independent oracles and exact fallback checks for isolated local execution."""
import os, random, subprocess, sys, tempfile
from pathlib import Path
from collections import Counter
exe=Path(sys.argv[1]).resolve(); baseline=Path(sys.argv[2]).resolve()
HEAD="""addm //Console//
Console.init()
function affine(x:(int);return:(int)):{return x*17+3}
function choose(x:(int),i:(int);return:(int)):{
    var y:(int)=x*17+i
    if(y%2==0):{return y+7}
    return y*3+1
}
function work(seed:(int),n:(int),d:(int);return:(int)):{
    var a:(int)=seed
    var acc:(int)=0
    for(var i:(int)=0,i<n,i++):{
        a=choose(a,i)%d
        acc=(acc+a)%d
    }
    return acc
}
function storage(seed:(int),n:(int),d:(int);return:(int)):{
    list items:(int)=[]
    var x:(int)=seed
    var a:(int)=0
    for(var i:(int)=0,i<n,i++):{
        x=affine(x)%d
        items.append(x)
    }
    items.sort()
    for(var i:(int)=0,i<items.len(),i++):{a+=items[i]*(i+1)}
    return a
}
function classify(n:(int);return:(int)):{
    var s:(string)=""
    var a:(int)=0
    for(var i:(int)=0,i<n,i++):{
        if(i%2==0):{s="Aé🙂 X"}
        else():{s="b𐀀界 X"}
        for(c:(char) in s):{
            if(c=='A' OR c=='é' OR c=='界'):{a+=5}
            else(if(c==' ')):{a+=2}
            else():{a++}
        }
    }
    return a
}
function wide(seed:(int),n:(int);return:(int)):{
    var x:(int)=seed
    for(var i:(int)=0,i<n,i++):{x=x*17+3}
    return x
}
function floors(x:(int),d:(int);return:(int)):{
    var a:(int)=0
    for(var i:(int)=0,i<9,i++):{a+=(x+i)/%d}
    return a
}
function nested(seed:(int),n:(int);return:(int)):{
    var a:(int)=seed
    for(var i:(int)=0,i<n,i++):{
        for(var j:(int)=0,j<5,j++):{
            if((i%3==0 AND j%2==0) OR (i%2==1 AND j%3==1)):{a+=i*j}
            else():{a-=j}
        }
    }
    return a
}
"""
rng=random.Random(9265); statements=[];expected=[]
def add(call, value):statements.append("Console.println("+call+")");expected.append(str(value))
for j in range(100):
    seed=rng.randrange(0,10000);n=rng.randrange(0,120);d=rng.choice([1,2,3,7,256,997,2147483647])
    a=seed;acc=0
    for i in range(n):
        y=a*17+i;a=(y+7 if y%2==0 else y*3+1)%d;acc=(acc+a)%d
    add(f"work({seed},{n},{d})",acc)
    x=seed;v=[]
    for i in range(n):x=(x*17+3)%d;v.append(x)
    add(f"storage({seed},{n},{d})",sum(x*(i+1) for i,x in enumerate(sorted(v))))
    add(f"classify({n})",sum(sum(5 if c in 'Aé界' else 2 if c==' ' else 1 for c in ('Aé🙂 X' if i%2==0 else 'b𐀀界 X')) for i in range(n)))
    seed=rng.choice([rng.randrange(-999,999),2**63-1,2**95,-2**71]);n=rng.randrange(0,8)
    x=seed
    for i in range(n): x=x*17+3
    add(f"wide({seed},{n})",x)
    d=rng.choice([-997,-3,-1,1,7,2**63-1])
    add(f"floors({seed},{d})",sum((seed+i)//d for i in range(9)))
    n=rng.randrange(0,100);seed=rng.randrange(-1000,1000);a=seed
    for i in range(n):
        for k in range(5):a+=i*k if (i%3==0 and k%2==0) or (i%2==1 and k%3==1) else -k
    add(f"nested({seed},{n})",a)
expected='\n'.join(expected)+'\n'
def run(exe,path,raw,jit,fmt=None):
    e=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM='1',LUMINO_LVM_LOCAL='1',LUMINO_CLVS='1',LUMINO_LVM_RAW=str(raw),LUMINO_LVM_JIT=str(jit),LUMINO_LVM_RAW_TRACE='1')
    p=subprocess.run([str(exe),str(path)],env=e,text=True,encoding="utf-8",capture_output=True,timeout=60)
    if p.returncode!=0:raise RuntimeError((str(exe),p.returncode,p.stdout[-300:],p.stderr[-1000:]))
    assert p.stdout==expected,(str(exe),raw,jit,next(((a,b) for a,b in zip(p.stdout.splitlines(),expected.splitlines()) if a!=b),None))
    traces=Counter(line.split()[2] for line in p.stderr.splitlines() if line.startswith("jit function "))
    return traces
with tempfile.TemporaryDirectory() as td:
    p=Path(td)/'test.lmno';p.write_text(HEAD+'\n'.join(statements),encoding='utf-8')
    run(baseline,p,0,0)
    run(exe,p,1,0)
    traces=run(exe,p,1,1)
    print("SOURCE_JIT",dict(traces))
    assert traces["work"] and traces["storage"] and traces["classify"],traces
    for fmt in (1,2):
        lmc=p.with_suffix(f'.{fmt}.lmc')
        subprocess.run([str(exe),'--compile',str(p),'--format',str(fmt),'-o',str(lmc)],check=True,timeout=90)
        print(f"LMC{fmt}_JIT",dict(run(exe,lmc,1,1)))
print("2400 independent oracle comparisons passed")
