"""Semantic parity and actual fast-frame execution, including overflow."""
import os
from pathlib import Path
import random
import re
import subprocess
import sys
import tempfile
exe = str(Path(sys.argv[1]).resolve())
root = Path(__file__).resolve().parent
def run(path, vm, local, clvs):
    env = dict(os.environ, LUMINO_LEGACY="0", LUMINO_VM=str(vm), LUMINO_LVM_LOCAL=str(local), LUMINO_CLVS=str(clvs))
    p = subprocess.run([exe, str(path)], env=env, encoding="utf-8", capture_output=True, timeout=30, check=True)
    return p.stdout
for vm,local,clvs in ((1,1,1),(1,0,1),(0,1,0),(1,1,0)):
    out=run(root/"native"/"lvm_local.lmno",vm,local,clvs)
    calls=int(re.search(r"^LOCAL_CALLS (\d+)$",out,re.M)[1])
    loops=int(re.search(r"^LOCAL_CALL_LOOPS (\d+)$",out,re.M)[1])
    assert "LOCAL_REGRESSION_OK" in out and (calls>0)==bool(vm and local) and (loops>0)==bool(vm and local),out
    print(vm,local,clvs,out.strip())
rng=random.Random(260)
program=['''addm //Console, math//
#[Console, math]#.init()
function arithmetic(x:(int), y:(int);return:(int)):{
    var sum:(int)=0
    for(var i:(int)=0,i<7,i++):{sum+=x*y-i}
    return sum
}
function mod_loop(x:(int),y:(int);return:(int)):{
    var sum:(int)=0
    for(var i:(int)=0,i<9,i++):{sum+=(x+i)%y}
    return sum
}
function scan(n:(int),target:(int);return:(int)):{
    var low:(int)=-12
    for(var i:(int)=low,i<=n,i+=3):{if(i%target==0):{return i}}
    return -99
}
function guarded(x:(int),y:(int);return:(bool)):{
    var ok:(bool)=FALSE
    if(x!=0 AND y%x==0):{ok=TRUE}
    return ok
}
function uniq(list seq:(any);return:(lst)):{
    var s:(set)=set(seq)
    list out
    for(v:(any) in s):{out.append(v)}
    return out
}
function rank(list nums:(any);return:(any)):{
    var out:(lst)=uniq(nums)
    if(out.len()<3):{return VOID}
    out.sort()
    return out[out.len()-3]
}
''']
for i in range(120):
    x=rng.choice([rng.randrange(-100000,100000),2**63-1,2**70,-2**71])
    y=rng.choice([rng.randrange(-100,101) or 1,2**63-1,-1,2**32])
    n=rng.randrange(-20,25);target=rng.randrange(-8,9) or 1
    seq=[rng.randrange(-10,11) for _ in range(rng.randrange(0,40))]
    order=sorted(set(seq))
    expected_scan=next((v for v in range(-12,n+1,3) if v%target==0),-99)
    program.extend([
        f"assert(arithmetic({x},{y})=={sum(x*y-i for i in range(7))})",
        f"assert(mod_loop({x},{y})=={sum((x+i)%y for i in range(9))})",
        f"assert(scan({n},{target})=={expected_scan})",
        f"assert(guarded({x},{y})=={'TRUE' if x!=0 and y%x==0 else 'FALSE'})",
        f"assert(uniq({seq})=={list(dict.fromkeys(seq))})",
        f"assert(rank({seq})=={order[-3] if len(order)>=3 else 'VOID'})",
    ])
program.append('Console.println("DIFFERENTIAL_OK")')
with tempfile.TemporaryDirectory() as td:
    path=Path(td)/"test.lmno";path.write_text("\n".join(program),encoding="utf-8")
    for vm,local,clvs in ((1,1,1),(1,0,1),(0,1,0),(1,1,0)):
        assert "DIFFERENTIAL_OK" in run(path,vm,local,clvs)
print("720 independent differential assertions passed in all four modes")
