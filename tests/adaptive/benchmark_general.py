"""Reproducible, independently verified 12-workload adaptive-mode matrix.

Runtime timings are measured without profile instrumentation. A separate
profile-json invocation records compilation and execution timing and counters.
Process RSS is measured via a small wait4 child launcher or Windows working-set
counters, never estimated from the language's allocation counters.
"""
import argparse,csv,json,os,random,statistics,subprocess,sys,tempfile,time
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("baseline",help="2.6.4 executable, or '-' if unavailable")
p.add_argument("candidate")
p.add_argument("--probe",help="wait4 launcher printing peak RSS KiB")
p.add_argument("--out",required=True)
p.add_argument("--repeats",type=int,default=5)
a=p.parse_args()
base=Path(a.baseline).resolve() if a.baseline!="-" else None
candidate=Path(a.candidate).resolve()
probe=Path(a.probe).resolve() if a.probe else None
benchdir=Path(__file__).resolve().parents[1]/"benchmarks"/"collections-264"/"benchmark12"
sys.path.insert(0,str(benchdir));import benchmark as b
source=benchdir/"benchmark.lmno"
if os.name=="nt":
    import ctypes as c
    from ctypes import wintypes as w
    class Counters(c.Structure):
        _fields_=[("cb",w.DWORD),("PageFaultCount",w.DWORD)]+[(s,c.c_size_t) for s in ("PeakWorkingSetSize","WorkingSetSize","QuotaPeakPagedPoolUsage","QuotaPagedPoolUsage","QuotaPeakNonPagedPoolUsage","QuotaNonPagedPoolUsage","PagefileUsage","PeakPagefileUsage")]
    get_mem=c.windll.psapi.GetProcessMemoryInfo;get_mem.argtypes=[w.HANDLE,c.POINTER(Counters),w.DWORD];get_mem.restype=w.BOOL
def launch(exe,file,args,env,data=b""):
    start=time.perf_counter();command=[str(exe),str(file),*args]
    if probe:
        proc=subprocess.run([str(probe),*command],input=data,env=env,capture_output=True,timeout=90)
        if proc.returncode:raise AssertionError((command,proc.returncode,proc.stdout,proc.stderr))
        return proc.stdout.decode(),(time.perf_counter()-start)*1000,int(proc.stderr.splitlines()[-1])/1024
    with tempfile.TemporaryFile() as inp,tempfile.TemporaryFile() as out,tempfile.TemporaryFile() as err:
        inp.write(data);inp.seek(0)
        proc=subprocess.Popen(command,stdin=inp,stdout=out,stderr=err,env=env);peak=0
        if os.name=="nt":
            while True:
                m=Counters();m.cb=c.sizeof(m)
                if get_mem(int(proc._handle),c.byref(m),m.cb):peak=max(peak,m.PeakWorkingSetSize)
                if proc.poll() is not None:break
                if time.perf_counter()-start>90:proc.kill();proc.wait();raise RuntimeError("timeout")
                time.sleep(.001)
        else:
            while True:
                pid,status,rusage=os.wait4(proc.pid,os.WNOHANG)
                if pid:
                    proc.returncode=os.waitstatus_to_exitcode(status);peak=rusage.ru_maxrss*(1 if sys.platform=="darwin" else 1024);break
                if time.perf_counter()-start>90:proc.kill();proc.wait();raise RuntimeError("timeout")
                time.sleep(.001)
        out.seek(0);err.seek(0);stdout=out.read().decode();stderr=err.read().decode(errors="replace")
        assert proc.returncode==0,(command,proc.returncode,stdout,stderr)
        return stdout,(time.perf_counter()-start)*1000,peak/1024**2 if peak else None
def check(text,expected):
    rows={}
    for line in text.splitlines():
        task,result,ms=line.split("|");rows[task]=(int(result),float(ms))
    assert {k:v[0] for k,v in rows.items()}==expected,(rows,expected)
    return sum(v[1] for v in rows.values()),{k:v[1] for k,v in rows.items()}
def cache_bytes(env):
    d=Path(env["LUMINO_CACHE_DIR"])/"adaptive-265"
    return sum(x.stat().st_size for x in d.glob("*") if x.is_file())
rng=random.Random(2652026)
modes=[("normal",[]),("cache-cold",["--cached-run"]),("cache-warm",["--cached-run"]),
       ("disk",["--disk-cache"]),("instant",["--incremental-run"]),("lazy",["--lazy-run"]),
       ("lazy-cache-cold",["--lazy-run","--cached-run"]),("lazy-cache-warm",["--lazy-run","--cached-run"]),
       ("low-memory",["--low-memory"]),("disk-low",["--disk-cache","--low-memory"]),
       ("instant-low",["--incremental-run","--low-memory"])]
if base:modes.insert(0,("2.6.4-stable",[]))
results=[];profiles=[];startup=[]
with tempfile.TemporaryDirectory(prefix="lm-adaptive-bench-") as tmp:
    root=Path(tmp);temp=root/"temp";temp.mkdir()
    tiny=root/"startup.lmno";tiny.write_text("pass\n")
    for label,vm,local in (("OptVM","1","1"),("GenVM","0","0"),("TypVM","1","0")):
        env=dict(os.environ,LUMINO_LEGACY="0",LUMINO_VM=vm,LUMINO_LVM_LOCAL=local,LUMINO_CLVS="1",LUMINO_DISK_TEMP_DIR=str(temp))
        def env_for(name,run):
            suffix="warm" if name.endswith("-warm") else str(run)
            return dict(env,LUMINO_CACHE_DIR=str(root/label/name/suffix))
        # Warm cache of the exact source before measuring its repeated launches.
        for name,flags in modes:
            if name.endswith("-warm"):
                d=b"314159\n1\n";expected={fn.__name__:fn(314159,1) for fn in b.TASKS}
                text,_,_=launch(candidate,source,flags,env_for(name,"prewarm"),d);check(text,expected)
        for iteration in range(a.repeats+1):
            seed=rng.randrange(1,2147483647);expected={fn.__name__:fn(seed,1) for fn in b.TASKS}
            data=f"{seed}\n1\n".encode();order=modes[:];rng.shuffle(order)
            for name,flags in order:
                exe=base if name=="2.6.4-stable" else candidate; e=env_for(name,iteration)
                stdout,wall,peak=launch(exe,source,flags,e,data)
                internal,tasks=check(stdout,expected)
                assert not list(temp.iterdir()),("leaked temp mapping",name,list(temp.iterdir()))
                if iteration:results.append(dict(engine=label,mode=name,seed=seed,wall_ms=wall,internal_ms=internal,peak_mib=peak,cache_bytes=cache_bytes(e),tasks=tasks))
            print(label,"validated",iteration,flush=True)
        for name,flags in modes:
            exe=base if name=="2.6.4-stable" else candidate
            if name.endswith("-warm"):
                launch(exe,tiny,flags,env_for(name,"startup-prewarm"))
            for index in range(5):
                e=env_for(name,"startup"+str(index))
                stdout,wall,peak=launch(exe,tiny,flags,e)
                assert not stdout.strip(),(name,stdout)
                startup.append(dict(engine=label,mode=name,wall_ms=wall,peak_mib=peak))
            if name=="2.6.4-stable":continue
            # This run is not part of measured performance medians.
            seed=314159;data=f"{seed}\n1\n".encode()
            e=env_for(name,"profile")
            proc=subprocess.run([str(candidate),str(source),*flags,"--profile-json"],input=data,env=e,capture_output=True,timeout=90)
            assert proc.returncode==0,(name,proc.stderr)
            check(proc.stdout.decode(),{fn.__name__:fn(seed,1) for fn in b.TASKS})
            stats=json.loads(proc.stderr.decode().splitlines()[-1]);profiles.append(dict(engine=label,mode=name,profile=stats,cache_bytes=cache_bytes(e)))
    env.update(LUMINO_VM="1",LUMINO_LVM_LOCAL="1")
    # Large initialized source package, only one of 3000 functions requested.
    home=root/"package-home";pkg=home/"packages"/"ext"/"bigpkg";pkg.mkdir(parents=True)
    (pkg/"bigpkg.lmno").write_text("".join(f"function f{i}(x:(int);return:(int)):{{return x+{i}}}\n" for i in range(3000)))
    client=root/"package-client.lmno";client.write_text('addm //Console, bigpkg//\n#[Console, bigpkg]#.init()\nConsole.println(bigpkg.f2999(1))\n')
    package=[]
    for name,flags in modes:
        exe=base if name=="2.6.4-stable" else candidate
        e=dict(env,LUMINO_HOME=str(home),LUMINO_CACHE_DIR=str(root/"package-cache"/name))
        if name.endswith("-warm"):launch(exe,client,flags,e)
        for i in range(5):
            if name.endswith("-cold"):e=dict(e,LUMINO_CACHE_DIR=str(root/"package-cache"/name/str(i)))
            out,wall,rss=launch(exe,client,flags,e);assert out.strip()=="3000",(name,out)
            package.append(dict(engine="OptVM",mode=name,wall_ms=wall,peak_mib=rss))
    # Real worker snapshot/append workload; expected result independent of VM.
    workers=root/"workers.lmno"
    workers.write_text('''addm //Console,multitasks//
#[Console,multitasks]#.init()
list data:(int)=[]
for(var i:(int)=0,i<200000,i++):{data.append((i*17)%99991)}
function work(n:(int);return:(int)):{data.append(n) return data.len()+data[-1]}
list ids:(int)=[]
for(var i:(int)=0,i<8,i++):{var id:(int)=multitasks.thread("work",(i,)) ids.append(id) multitasks.start(id)}
multitasks.joinAll()
var total:(int)=0
for(id:(int) in ids):{total+=multitasks.result(id) multitasks.release(id)}
assert(data.len()==200000)
Console.println(total)
''')
    worker_results=[]
    for name,flags in modes:
        exe=base if name=="2.6.4-stable" else candidate
        e=dict(env,LUMINO_CACHE_DIR=str(root/"worker-cache"/name),LUMINO_MULTITASKS_POOL_SIZE="8")
        if name.endswith("-warm"):launch(exe,workers,flags,e)
        for i in range(3):
            if name.endswith("-cold"):e=dict(e,LUMINO_CACHE_DIR=str(root/"worker-cache"/name/str(i)))
            out,wall,rss=launch(exe,workers,flags,e);assert int(out.strip())==8*200001+sum(range(8)),(name,out)
            worker_results.append(dict(engine="OptVM",mode=name,wall_ms=wall,peak_mib=rss))
    # Object construction/method calls and Unicode indexing/iteration.
    classes=root/"classes-unicode.lmno"
    classes.write_text('addm //Console//\nConsole.init()\nclass Counter:{\n    var value:(int)=0\n    function inc(n:(int);return:(VOID)):{self.value+=n}\n    function get(;return:(int)):{return self.value}\n}\nvar total:(int)=0\nfor(var i:(int)=0,i<4000,i++):{\n    dynamique obj=Counter()\n    obj.inc(i)\n    total+=obj.get()\n}\nassert(total==7998000)\nvar text:(string)="é中🌟a"\nvar count:(int)=0\nfor(var i:(int)=0,i<4000,i++):{\n    assert(text.len()==4 AND text[1]==\'中\' AND text[2]==\'🌟\')\n    for(c:(char) in text):{if(c!=\'a\'):{count++}}\n}\nConsole.println(total,":",count)\n',encoding="utf-8")
    class_results=[]
    for name,flags in modes:
        exe=base if name=="2.6.4-stable" else candidate
        e=dict(env,LUMINO_CACHE_DIR=str(root/"classes-cache"/name))
        if name.endswith("-warm"):launch(exe,classes,flags,e)
        for i in range(5):
            if name.endswith("-cold"):e=dict(e,LUMINO_CACHE_DIR=str(root/"classes-cache"/name/str(i)))
            out,wall,rss=launch(exe,classes,flags,e);assert out.strip()=="7998000:12000",(name,out)
            class_results.append(dict(engine="OptVM",mode=name,wall_ms=wall,peak_mib=rss))

report=dict(platform=sys.platform,architecture=os.uname().machine if hasattr(os,"uname") else os.environ.get("PROCESSOR_ARCHITECTURE"),
            repetitions=a.repeats,baseline=str(base) if base else None,measurements=results,profiles=profiles,startup=startup,source_package=package,multitasks=worker_results,classes_unicode=class_results)
dest=Path(a.out);dest.write_text(json.dumps(report,indent=2),encoding="utf-8")
with dest.with_suffix(".csv").open("w",newline="",encoding="utf-8") as f:
    fields=["engine","mode","seed","wall_ms","internal_ms","peak_mib","cache_bytes"]
    writer=csv.DictWriter(f,fieldnames=fields,extrasaction="ignore");writer.writeheader();writer.writerows(results)
for label in ("OptVM","GenVM","TypVM"):
    for name,_ in modes:
        rows=[r for r in results if r["engine"]==label and r["mode"]==name]
        rss=[r["peak_mib"] for r in rows if r["peak_mib"] is not None]
        print(label,name,"wall",round(statistics.median(r["wall_ms"] for r in rows),3),"ms","internal",round(statistics.median(r["internal_ms"] for r in rows),3),"ms","peak",round(statistics.median(rss),3) if rss else None,"MiB")
print("ADAPTIVE_GENERAL_BENCHMARK_OK",len(results)*len(b.TASKS),"verified measured workload results")
