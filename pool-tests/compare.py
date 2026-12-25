"""Paired, assertion-checked worker dispatch benchmark on equivalent engines."""
import json, os, re, statistics, subprocess, sys, tempfile
from pathlib import Path

baseline, candidate = [Path(arg).resolve() for arg in sys.argv[1:3]]
out = Path(sys.argv[3]).resolve()
out.mkdir(parents=True, exist_ok=True)
header = '''
addm //Console, multitasks, time//
#[Console, multitasks, time]#.init()
function tiny(n:(int); return:(int)):{return n+1}
'''
cases = {
    "sequential_256": '''
var started:(float)=time.start()
var total:(int)=0
for(var i:(int)=0,i<256,i++):{
    var t:(int)=multitasks.thread(tiny,(i,))
    multitasks.start(t)
    multitasks.join(t)
    total+=multitasks.result(t)
    multitasks.release(t)
}
var spent:(float)=time.end(started)
assert(total==32896)
Console.println("POOL_TIME ",spent)
''',
    "waves_16x16": '''
var started:(float)=time.start()
var total:(int)=0
for(var wave:(int)=0,wave<16,wave++):{
    list ids:(int)=[]
    for(var i:(int)=0,i<16,i++):{
        var t:(int)=multitasks.thread(tiny,(wave*16+i,))
        ids.append(t)
        multitasks.start(t)
    }
    multitasks.joinAll()
    for(var i:(int)=0,i<16,i++):{
        total+=multitasks.result(ids[i])
        multitasks.release(ids[i])
    }
}
var spent:(float)=time.end(started)
assert(total==32896)
Console.println("POOL_TIME ",spent)
''',
}
rows=[]
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/"benchmark.lmno"
    for case, body in cases.items():
        path.write_text(header+body,encoding="utf-8")
        for mode in ("1","0"):
            env=dict(os.environ,LUMINO_LEGACY="0",LUMINO_VM=mode,LUMINO_MULTITASKS_POOL_SIZE="16")
            samples={"baseline":[],"candidate":[]}
            def run(exe):
                r=subprocess.run([str(exe),str(path)],cwd=path.parent,env=env,capture_output=True,encoding="utf-8",timeout=60)
                if r.returncode: raise RuntimeError(f"{exe}: {r.returncode} {r.stdout} {r.stderr}")
                m=re.search(r"^POOL_TIME (\S+)$",r.stdout,re.M)
                if not m: raise RuntimeError(r.stdout)
                return float(m[1])
            run(baseline);run(candidate)
            engines=[("baseline",baseline),("candidate",candidate)]
            for i in range(7):
                order=engines if i%2==0 else engines[::-1]
                for key,exe in order:samples[key].append(run(exe))
            med={key:statistics.median(v) for key,v in samples.items()}
            row=dict(case=case,vm=int(mode),median_s=med,
                     speedup=med["baseline"]/med["candidate"],
                     paired_speedups=[a/b for a,b in zip(samples["baseline"],samples["candidate"])], samples=samples)
            rows.append(row)
            print("POOL_SUMMARY",json.dumps(row),flush=True)
            (out/"pool_results.json").write_text(json.dumps(rows,indent=2),encoding="utf-8")
print("POOL_COMPLETE",len(rows),flush=True)
