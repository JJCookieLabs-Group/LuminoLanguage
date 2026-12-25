import json, os, re, statistics, subprocess, sys, tempfile
from pathlib import Path
exe=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).resolve();out.mkdir(parents=True,exist_ok=True)
rows=[]
for mode in ("1","0"):
    for used in (False,True):
        for n in (0,1,4,8):
            for trial in range(1,4):
                func="consume" if used else "unrelated"
                expected=14 if used else 42
                src=f'''
addm //Console, multitasks, rescon, time//
#[Console, multitasks, rescon, time]#.init()
dict payload
for(var i:(int)=0,i<100000,i++):{{payload[i]=i*2}}
function consume(; return:(int)):{{
    time.sleep(1.0)
    return payload[7]
}}
function unrelated(; return:(int)):{{
    time.sleep(1.0)
    return 42
}}
function measure(s:(string); return:(VOID)):{{
    Console.println("RAM ",s," ",rescon.memory()," ",rescon.memory_peak()," ",multitasks.active().len())
}}
measure("base")
list ids:(int)=[]
for(var i:(int)=0,i<{n},i++):{{ids.append(multitasks.thread({func},()))}}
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
                with tempfile.TemporaryDirectory() as d:
                    path=Path(d)/"measure.lmno";path.write_text(src,encoding="utf-8")
                    env=dict(os.environ,LUMINO_LEGACY="0",LUMINO_VM=mode)
                    env.pop("LUMINO_MULTITASKS_SNAPSHOT",None)
                    p=subprocess.run([str(exe),str(path)],env=env,encoding="utf-8",errors="replace",capture_output=True,timeout=45)
                    stages={k:dict(rss=int(r),peak=int(h),active=int(a)) for k,r,h,a in re.findall(r"^RAM (\w+) (\d+) (\d+) (\d+)$",p.stdout,re.M)}
                    ok=p.returncode==0 and set(stages)=={"base","created","running","released"} and stages["running"]["active"]==n
                    row=dict(mode="optimized" if mode=="1" else "generic",uses_payload=used,workers=n,trial=trial,ok=ok,stages=stages,error=p.stderr if not ok else "")
                    rows.append(row);print("SMART_RESULT",json.dumps(row),flush=True)
                    (out/"results.json").write_text(json.dumps(rows,indent=2))
summary=[]
for mode in ("optimized","generic"):
    for used in (False,True):
        for n in (0,1,4,8):
            group=[r for r in rows if r["ok"] and r["mode"]==mode and r["uses_payload"]==used and r["workers"]==n]
            if not group:continue
            entry=dict(mode=mode,uses_payload=used,workers=n,valid=len(group))
            for stage in ("base","created","running","released"):
                entry[stage]={field:int(statistics.median(r["stages"][stage][field] for r in group)) for field in ("rss","peak")}
            summary.append(entry);print("SMART_SUMMARY",json.dumps(entry),flush=True)
(out/"summary.json").write_text(json.dumps(summary,indent=2))
sys.exit(1 if any(not r["ok"] for r in rows) else 0)
