"""Differential checks for packed list/tuple operations and large argv lookup."""
import os
import pathlib
import random
import subprocess
import sys
import tempfile

engine=pathlib.Path(sys.argv[1]).resolve()
rng=random.Random(263)
checks=0
lines=['addm //Console, codeExtension//',
       '#[Console, codeExtension]#.init()']
def literal(x): return "["+",".join(map(str,x))+"]"
def check(expr):
    global checks
    checks+=1
    lines.append("assert("+expr+")")

# Arithmetic runs, repeated runs, narrow and wide vectors, BigInt fallback,
# and the signed step boundary.
vectors=[[],[7],[7]*12,list(range(-20,21,2)),list(range(30,-31,-3)),
         [3,1,7,3,-9,3],[2**40,-2**40,2**40,9],
         [0,-9223372036854775808],[2**63,1,2**63]]
vectors += [[rng.randint(-128,128) for _ in range(rng.randrange(2,35))] for _ in range(32)]
for n,initial in enumerate(vectors):
    v=f"a{n}";alias=f"alias{n}";copy=f"copy{n}";a=initial[:]
    lines.append(f"list {v}:(int)="+literal(a))
    lines.append(f"var {alias}:(lst)={v}")
    lines.append(f"var {copy}:(lst)={v}.copy()")
    for step in range(18):
        choice=rng.choice(["append","reverse","pop","del","find","count","clear"])
        if choice=="append":
            x=rng.choice([rng.randint(-500,500),2**40,-2**40])
            lines.append(f"{v}.append({x})");a.append(x)
        elif choice=="reverse":
            lines.append(f"{v}.reverse()");a.reverse()
        elif choice in ("pop","del") and a:
            i=rng.randrange(-len(a),len(a));x=a.pop(i)
            check(f"{v}.{choice}({i})=={x}")
        elif choice=="clear":
            lines.append(f"{v}.clear()");a.clear()
        else:
            needle=rng.choice(a+[999]) if a else 999
            check(f"{v}.find({needle})=={a.index(needle) if needle in a else -1}")
            check(f"{v}.count({needle})=={a.count(needle)}")
        check(f"{v}=="+literal(a))
        check(f"{alias}=="+literal(a))
        check(f"{copy}=="+literal(initial))
    if a:
        x=a.pop();check(f"{v}.pop()=={x}")
    check(f"{alias}=="+literal(a))

lines+=['list seq:(int)=[]',
        'for (var i:(int)=0,i<50000,i++):{seq.append(i*2)}']
check("seq.find(98764)==49382")
check("seq.find(98765)==-1")
check("seq.count(98764)==1")
check("seq.count(98764.0)==1")
lines+=['var saved:(lst)=seq.copy()','seq.reverse()']
check("seq[0]==99998")
check("saved[0]==0")
check("seq.pop()==0")
check("seq.del(0)==99998")
check("seq.len()==49998")
lines+=['seq.clear()']
check("seq.len()==0")
check("saved.len()==50000")
lines+=['tuple t:(int)=(2,4,6,8,10)']
check("t.find(6)==2")
check("t.count(6)==1")
check("t.count(6.0)==1")
lines+=['var caught:(int)=0','try:{seq.pop()}except():{caught++}','try:{seq.del(-1)}except():{caught++}']
check("caught==2")
# Verify indexed args does not affect order, duplicates, Unicode, empty values.
args=[f"--flag-{i}" for i in range(96)]+["中文","","a b","--flag-1"]
check(f"codeExtension.argc()=={len(args)}")
check('codeExtension.hasArg("--flag-95")')
check('NOT codeExtension.hasArg("--missing")')
check('codeExtension.hasArg("中文")')
check('codeExtension.hasArg("")')
check('codeExtension.arg(0)=="--flag-0"')
check('codeExtension.arg(99)=="--flag-1"')
lines.append(f'Console.println("OK {checks}")')
with tempfile.TemporaryDirectory() as td:
    root=pathlib.Path(td)
    src=root/"packed.lmno";src.write_text("\n".join(lines)+"\n",encoding="utf-8")
    def run(*a,vm="1",clvs="1",local="1"):
        p=subprocess.run([str(engine),*map(str,a)],cwd=root,
          env=dict(os.environ,LUMINO_LEGACY="0",LUMINO_VM=vm,LUMINO_CLVS=clvs,LUMINO_LVM_LOCAL=local),
          capture_output=True,text=True,encoding="utf-8",timeout=120)
        if p.returncode:raise AssertionError((a[:1],vm,clvs,p.stdout[-1000:],p.stderr[-2000:]))
        return p.stdout.strip()
    compiled=[]
    for fmt in ("1","2"):
        dest=root/f"packed-{fmt}.lmc";run("--compile",src,"--format",fmt,"-o",dest);compiled.append(dest)
    for vm,local,clvs in (("1","1","1"),("1","0","1"),("0","0","1"),("1","1","0"),("1","0","0"),("0","0","0")):
        for path in [src,*compiled]:
            out=run(path,*args,vm=vm,clvs=clvs,local=local)
            assert out==f"OK {checks}",(path,vm,clvs,out)
            print("PASS",path.suffix,path.stem,vm,local,clvs,checks,flush=True)
print("COMPACT_OPS_OK",checks*18)
