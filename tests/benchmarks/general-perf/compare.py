"""Measure independently seeded real workloads, baseline and candidate interleaved."""
import argparse, json, os, random, statistics, subprocess
from pathlib import Path
import benchmark as b
parser=argparse.ArgumentParser()
parser.add_argument("baseline",type=Path);parser.add_argument("candidate",type=Path)
parser.add_argument("--out",type=Path,required=True)
parser.add_argument("--repeats",type=int,default=7)
parser.add_argument("--scale",type=int,default=1)
args=parser.parse_args()
rng=random.Random(38491)
source=Path(__file__).with_name("benchmark.lmno")
env=dict(os.environ,LUMINO_LEGACY="0",LUMINO_VM="1",LUMINO_LVM_LOCAL="1",LUMINO_CLVS="1")
engines={"baseline":args.baseline.resolve(),"candidate":args.candidate.resolve()}
samples={k:[] for k in engines}
for i in range(args.repeats+1):
    seed=rng.randrange(1,2147483647);order=list(engines);rng.shuffle(order)
    expected={f.__name__:f(seed,args.scale) for f in b.TASKS}
    for key in order:
        p=subprocess.run([str(engines[key]),str(source)],input=f"{seed}\n{args.scale}\n",
                         text=True,encoding="utf-8",capture_output=True,env=env,check=True,timeout=90)
        rows={}
        for line in p.stdout.splitlines():
            task,value,elapsed=line.split("|");rows[task]=(int(value),float(elapsed))
        assert {k:v[0] for k,v in rows.items()}==expected,(key,seed,rows,expected)
        if i:samples[key].append({"seed":seed,**{k:v[1] for k,v in rows.items()}})
medians={k:{task:statistics.median(s[task] for s in rows) for task in expected} for k,rows in samples.items()}
report={"medians":medians,"total":{k:sum(v.values()) for k,v in medians.items()},"samples":samples}
args.out.write_text(json.dumps(report,indent=2),encoding="utf-8")
print(json.dumps(report["medians"],indent=2)); print(json.dumps(report["total"],indent=2))
