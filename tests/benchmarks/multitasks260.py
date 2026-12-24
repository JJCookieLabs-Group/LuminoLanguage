"""Verify actual overlapping native task execution and CPU workload parity."""
import os, pathlib, subprocess, sys, tempfile, re, statistics
exe=pathlib.Path(sys.argv[1]).resolve()
source=r'''
addm //lumlan, multitasks, time//
#[lumlan, multitasks, time]#.init()
lumlan.defin("pause",(),return:(int)):{time.sleep(0.25) return 42}
lumlan.defin("work",(seed:(int)),return:(int)):{
    var x:(int)=seed
    for(var i:(int)=0,i<3000000,i++):{
        x=(x*31+i)%1000003
    }
    return x
}
var t:(float)=time.start()
var p:(int)=multitasks.thread("pause",())
var q:(int)=multitasks.thread("pause",())
multitasks.start(p)
multitasks.start(q)
multitasks.joinAll()
assert(multitasks.result(p)==42 AND multitasks.result(q)==42)
lumlan.cprint("OVERLAP ",time.end(t),"\n")
t=time.start()
var x:(int)=function("work",(1,))
var y:(int)=function("work",(2,))
lumlan.cprint("SERIAL ",time.end(t),"\n")
t=time.start()
var a:(int)=multitasks.thread("work",(1,))
var b:(int)=multitasks.thread("work",(2,))
multitasks.start(a)
multitasks.start(b)
multitasks.joinAll()
assert(multitasks.result(a)==x AND multitasks.result(b)==y)
lumlan.cprint("PARALLEL ",time.end(t),"\n")
'''
with tempfile.TemporaryDirectory() as d:
    p=pathlib.Path(d)/"bench.lmno";p.write_text(source)
    for mode in ("1","0"):
        rows=[]
        for _ in range(3):
            run=subprocess.run([str(exe),str(p)],env=dict(os.environ,LUMINO_VM=mode),text=True,capture_output=True,timeout=120,check=True)
            row={k:float(v) for k,v in re.findall(r"(OVERLAP|SERIAL|PARALLEL) ([0-9.eE+-]+)",run.stdout)}
            assert len(row)==3,run.stdout
            rows.append(row)
        med={k:statistics.median(r[k] for r in rows) for k in rows[0]}
        print("MULTITASK_BENCH",mode,med,"speedup",med["SERIAL"]/med["PARALLEL"],flush=True)
        assert med["OVERLAP"]<0.45,med
