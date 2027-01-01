"""Small reproducible local disk-mode benchmark (Linux peak RSS via wait4)."""
import os
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile
import time

engine=Path(sys.argv[1]).resolve()
launcher=Path(sys.argv[2]).resolve() if len(sys.argv)>2 else None
with tempfile.TemporaryDirectory(prefix="lm-disk-bench-") as td:
    d=Path(td);src=d/"large.lmno"
    src.write_text("var x:(int)=0\n"+"x+=1\n"*50000+"from #Console# use {println(x)}\n")
    env=dict(os.environ,LUMINO_DISK_TEMP_DIR=str(d))
    def run(flag):
        args=[str(engine),str(src),*flag]
        t=time.perf_counter()
        p=subprocess.run(([str(launcher)] if launcher else [])+args,env=env,capture_output=True,timeout=60)
        ms=(time.perf_counter()-t)*1000
        assert p.returncode==0 and p.stdout.strip()==b"50000",(p.returncode,p.stdout,p.stderr)
        peak=int(p.stderr.decode().strip())/1024 if launcher else None
        return ms,peak
    modes=[("normal",[]),("disk",["--disk-cache"])]
    if "--instant" in sys.argv[3:]:modes.append(("instant",["--progressive-run"]))
    for _,flag in modes:run(flag)
    samples={label:[] for label,_ in modes}
    for _ in range(7):
        for label,flag in modes:samples[label].append(run(flag))
    for label,results in samples.items():
        print(label,"median_ms",round(statistics.median(r[0] for r in results),3),"median_peak_mib",round(statistics.median(r[1] for r in results),3) if launcher else None)
    print("source_bytes",src.stat().st_size,"statements",50002)
