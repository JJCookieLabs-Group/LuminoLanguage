"""Check typed list calls, Unicode snapshot loops, branches and BigInt against independent oracles."""
import json, os, random, subprocess, sys, tempfile
from pathlib import Path
exe=Path(sys.argv[1]).resolve();test=Path(__file__).with_name("local_general_264.lmno")
def run(path,vm="1",local="1",clvs="1"):
    return subprocess.check_output([str(exe),str(path)],env=dict(os.environ,LUMINO_LEGACY="0",LUMINO_VM=vm,LUMINO_LVM_LOCAL=local,LUMINO_CLVS=clvs),encoding="utf-8",timeout=90)
rng=random.Random(274)
source=test.read_text(encoding="utf-8").split("Console.println(typed_work")[0]
out=[];expected=[]
for i in range(120):
    n=rng.randrange(0,80);out.append(f"Console.println(typed_work({n}))");expected.append(str([j*5-3 for j in range(n)]))
    n=rng.randrange(0,120);out.append(f"Console.println(total({n}))");expected.append(str(sum(j*17+(7 if j%2==0 else -9) for j in range(n))))
    n=rng.randrange(-(1<<95),(1<<95));out.append(f"Console.println(wide({n}))")
    for _ in range(3):n=n*5-3
    expected.append(str(n))
    s=''.join(rng.choice(' abc界é🙂X𐀀') for _ in range(rng.randrange(0,30)))
    out.append("Console.println(score("+json.dumps(s,ensure_ascii=False)+"))")
    acc=0
    for c in s:
        if c==' ':continue
        acc+=5 if c in '界é🙂' else 1
        if c=='X':break
    expected.append(str(acc*5))
expected='\n'.join(expected)+'\n'
with tempfile.TemporaryDirectory() as td:
    p=Path(td)/"test.lmno";p.write_text(source+'\n'.join(out),encoding="utf-8")
    for mode in (("0","1","1"),("1","1","1"),("1","1","0"),("1","0","1")):
        assert run(p,*mode)==expected,mode
    for fmt in ("1","2"):
        lmc=p.with_name(f"test{fmt}.lmc")
        subprocess.run([str(exe),"--compile",str(p),"--format",fmt,"-o",str(lmc)],check=True,timeout=90)
        assert run(lmc)==expected,fmt
print("LOCAL_GENERAL_PERF_OK",len(out)*6)
