"""Measure working set of normal and low-memory strategies, with an oracle."""
import os,subprocess,tempfile,time,statistics,sys,json
from pathlib import Path
engine=Path(sys.argv[1]).resolve()
probe=Path(sys.argv[2]).resolve() if len(sys.argv)>2 and sys.argv[2]!="-" else None
reference=Path(sys.argv[3]).resolve() if len(sys.argv)>3 else None
if os.name=="nt":
    import ctypes as c
    from ctypes import wintypes as w
    class Counters(c.Structure):
        _fields_=[("cb",w.DWORD),("PageFaultCount",w.DWORD)]+[(s,c.c_size_t) for s in ("PeakWorkingSetSize","WorkingSetSize","QuotaPeakPagedPoolUsage","QuotaPagedPoolUsage","QuotaPeakNonPagedPoolUsage","QuotaNonPagedPoolUsage","PagefileUsage","PeakPagefileUsage")]
    get_mem=c.windll.psapi.GetProcessMemoryInfo;get_mem.argtypes=[w.HANDLE,c.POINTER(Counters),w.DWORD];get_mem.restype=w.BOOL
def run(path,opts,env,executable=engine):
    t=time.perf_counter();args=[str(executable),str(path),*opts]
    if probe:
        r=subprocess.run([str(probe),*args],env=env,capture_output=True,timeout=90)
        return r.stdout.strip(),(time.perf_counter()-t)*1000,int(r.stderr.strip())/1024,r.returncode
    if os.name=="nt":
        peak=0
        with tempfile.TemporaryFile() as out,tempfile.TemporaryFile() as err:
            p=subprocess.Popen(args,env=env,stdout=out,stderr=err)
            while True:
                m=Counters();m.cb=c.sizeof(m)
                if get_mem(int(p._handle),c.byref(m),m.cb):peak=max(peak,m.PeakWorkingSetSize)
                if p.poll() is not None:break
                if time.perf_counter()-t>90:p.kill();p.wait();raise RuntimeError("timeout")
                time.sleep(.001)
            out.seek(0)
            return out.read().strip(),(time.perf_counter()-t)*1000,peak/1024**2,p.returncode
    # macOS wait4 reports bytes; Linux without the small C probe reports KiB.
    with tempfile.TemporaryFile() as out,tempfile.TemporaryFile() as err:
        p=subprocess.Popen(args,env=env,stdout=out,stderr=err)
        _,status,usage=os.wait4(p.pid,0);p.returncode=os.waitstatus_to_exitcode(status)
        out.seek(0)
        return out.read().strip(),(time.perf_counter()-t)*1000,usage.ru_maxrss/(1024**2 if sys.platform=="darwin" else 1024),p.returncode
with tempfile.TemporaryDirectory(prefix="lm-lowmem-bench-") as td:
    root=Path(td);env=dict(os.environ,LUMINO_DISK_TEMP_DIR=td)
    small=root/"small.lmno"
    # Pause briefly after output so Windows can sample the live process.
    small.write_text('addm //Console,time//\n#[Console,time]#.init()\nConsole.println(42)\ntime.sleep(0.025)\n')
    large=root/"large.lmno";large.write_text("var x:(int)=0\n"+"x+=1\n"*50000+"from #Console# use {println(x)}\n")
    for path,oracle in ((small,b"42"),(large,b"50000")):
        modes=[("normal",[]),("low-memory",["--low-memory"]),("instant-low",["--incremental-run","--low-memory"])]
        samples={name:[] for name,_ in modes}
        for name,opts in modes:run(path,opts,env)
        for _ in range(7):
            for name,opts in modes:
                out,ms,ram,code=run(path,opts,env)
                assert code==0 and out==oracle and ram>0,(path,name,out,code,ram)
                samples[name].append((ms,ram))
        peaks={name:statistics.median(r[1] for r in rows) for name,rows in samples.items()}
        for name,rows in samples.items():
            print(path.name,name,"ms",round(statistics.median(r[0] for r in rows),3),"peak_MiB",round(peaks[name],3))
        if path==large:
            # The normal compiler now releases ASTs/tokens early. Preserve the
            # original reduction gate against the pinned older normal runtime,
            # not against a moving baseline which itself becomes much leaner.
            assert peaks["low-memory"]<=peaks["normal"]*1.10+0.25,peaks
            assert peaks["instant-low"]<=peaks["normal"]*1.10+0.25,peaks
            if reference:
                before=[]
                for _ in range(5):
                    out,ms,ram,code=run(path,[],env,reference)
                    assert code==0 and out==oracle and ram>0,(path,out,code,ram)
                    before.append(ram)
                original=statistics.median(before)
                print("reference normal peak_MiB",round(original,3))
                assert peaks["low-memory"]<original*.7,(original,peaks)
                assert peaks["instant-low"]<original*.3,(original,peaks)
print("LOW_MEMORY_BENCHMARK_OK")
