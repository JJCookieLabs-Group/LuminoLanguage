"""Measure actual used strings and flat mixed scalar collections, same runner."""
import json, os, re, statistics, subprocess, sys, tempfile
from pathlib import Path
baseline,candidate=(Path(x).resolve() for x in sys.argv[1:3])
out=Path(sys.argv[3]).resolve()
out.mkdir(parents=True,exist_ok=True)
HEADER='addm //Console, multitasks, rescon, time//\n#[Console, multitasks, rescon, time]#.init()\n'
CASES={
    "long_string": (r'''var payload:(string)="é🙂ab"*1000000
function consume(; return:(int)):{
    assert(payload[0]=="é" AND payload[-1]=="b")
    var result:(int)=payload.len()
    time.sleep(1.0)
    return result
}
''', 4000000),
    "flat_collections": (r'''list data=[]
dict payload
set tags
for(var i:(int)=0,i<40000,i++):{
    data.append(i+1)
    data.append("item\f{i}")
    payload["key\f{i}"]=i*2+1
    tags.add("tag\f{i}")
}
function consume(; return:(int)):{
    assert(data[1]=="item0" AND data[0]==1 AND payload["key12345"]==24691 AND "tag12345" in tags)
    var result:(int)=data.len()+payload.len()+tags.len()
    time.sleep(1.0)
    return result
}
''', 160000),
}
def program(setup,n,expected):
    return HEADER+setup+f'''
function measure(s:(string); return:(VOID)):{{
    Console.println("RAM ",s," ",rescon.memory()," ",rescon.memory_peak()," ",multitasks.active().len())
}}
measure("base")
list ids:(int)=[]
for(var i:(int)=0,i<{n},i++):{{ids.append(multitasks.thread(consume,()))}}
measure("created")
for(var i:(int)=0,i<{n},i++):{{multitasks.start(ids[i])}}
time.sleep(0.2)
measure("running")
multitasks.joinAll()
for(var i:(int)=0,i<{n},i++):{{
    assert(multitasks.result(ids[i])=={expected})
    multitasks.release(ids[i])
}}
measure("released")
'''
rows=[]
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/"measure.lmno"
    for case,(src,expected) in CASES.items():
        for mode in ("1","0"):
            for workers in (0,4,8):
                p.write_text(program(src,workers,expected),encoding="utf-8")
                for trial in range(3):
                    order=[("baseline",baseline),("candidate",candidate)]
                    if trial%2:order.reverse()
                    for label,exe in order:
                        env=dict(os.environ,LUMINO_LEGACY="0",LUMINO_VM=mode)
                        env.pop("LUMINO_MULTITASKS_SNAPSHOT",None)
                        proc=subprocess.run([str(exe),str(p)],cwd=d,env=env,encoding="utf-8",errors="replace",capture_output=True,timeout=60)
                        stages={k:dict(rss=int(r),peak=int(h),active=int(a)) for k,r,h,a in re.findall(r"^RAM (\w+) (\d+) (\d+) (\d+)$",proc.stdout,re.M)}
                        ok=proc.returncode==0 and set(stages)=={"base","created","running","released"} and stages["running"]["active"]==workers
                        row=dict(case=case,vm=int(mode),workers=workers,trial=trial+1,version=label,ok=ok,stages=stages,error=proc.stderr if not ok else "")
                        rows.append(row);print("EXTENDED_COW_RESULT",json.dumps(row),flush=True)
                        (out/"extended_cow_results.json").write_text(json.dumps(rows,indent=2))
                        if not ok:raise RuntimeError(row)
summary=[]
for case in CASES:
    for mode in (1,0):
        for workers in (0,4,8):
            group={"case":case,"vm":mode,"workers":workers}
            for label in ("baseline","candidate"):
                selected=[r for r in rows if r["case"]==case and r["vm"]==mode and r["workers"]==workers and r["version"]==label]
                group[label]={stage:{field:int(statistics.median(r["stages"][stage][field] for r in selected)) for field in ("rss","peak","active")} for stage in ("base","created","running","released")}
            summary.append(group);print("EXTENDED_COW_SUMMARY",json.dumps(group),flush=True)
(out/"extended_cow_summary.json").write_text(json.dumps(summary,indent=2))
print("EXTENDED_COW_COMPLETE",len(rows),flush=True)
