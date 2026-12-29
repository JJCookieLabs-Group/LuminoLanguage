"""Stress the experimental native engine without depending on benchmark patterns."""
import ctypes
import json
import os
from pathlib import Path
import random
import subprocess
import sys
import tempfile
import threading
import time

EXE = Path(sys.argv[1]).resolve()
BASE = Path(sys.argv[2]).resolve()
REPORT = Path(sys.argv[3]).resolve()
RNG = random.Random(261709)
LIMIT = 2**63-1
DIVISORS = [1, 2, 3, 5, 7, 16, 97, 65521, 2147483647, 2**32-1, 2**63-1, -1, -3, -97]
HEAD = """addm //Console//
Console.init()
function transform(x:(int),i:(int);return:(int)):{
    var y:(int)=x*19+i
    if (y%7==0):{return y-9}
    else():{return y+13}
}
function repeated(seed:(int),n:(int);return:(int)):{
    var x:(int)=seed
    var acc:(int)=0
    for (var i:(int)=0,i<n,i++):{
        x=transform(x,i)%65521
        acc=(acc+x)%2147483647
    }
    return acc
}
function storage(seed:(int),n:(int);return:(int)):{
    list items:(int)=[]
    var x:(int)=seed
    var acc:(int)=0
    for (var i:(int)=0,i<n,i++):{
        x=(x*19+3)%65521
        items.append(x)
    }
    items.sort()
    for (var j:(int)=0,j<items.len(),j++):{
        acc+=items[j]*(j+1)
    }
    if (items.len()>0):{acc+=items[-1]}
    return acc
}
function weights(seed:(int),n:(int);return:(int)):{
    var s:(string)=""
    var a:(int)=seed
    for (var i:(int)=0,i<n,i++):{
        if (i%2==0):{s="Aé🙂 X"}
        else():{s="b𐀀界 X"}
        for (c:(char) in s):{
            if (c=='A' OR c=='é' OR c=='界'):{a+=5}
            else(if(c==' ')):{a-=7}
            else():{a++}
        }
    }
    return a
}
"""
for k, d in enumerate(DIVISORS):
    HEAD += f"""function const_calc_{k}(x:(int),n:(int);return:(int)):{{
    var a:(int)=0
    for (var i:(int)=0,i<n,i++):{{
        a+=(x+i)%({d})
        a+=(x+i)/%({d})
    }}
    return a
}}
"""

def oracle_work(seed, n):
    x=seed;acc=0
    for i in range(n):
        y=x*19+i
        x=(y-9 if y%7==0 else y+13)%65521
        acc=(acc+x)%2147483647
    return acc

def oracle_storage(seed,n):
    x=seed;v=[]
    for _ in range(n):
        x=(x*19+3)%65521;v.append(x)
    v.sort()
    return sum(x*(j+1) for j,x in enumerate(v))+(v[-1] if v else 0)

def oracle_weight(seed,n):
    for i in range(n):
        for c in ('Aé🙂 X' if i%2==0 else 'b𐀀界 X'):
            seed += 5 if c in 'Aé界' else -7 if c==' ' else 1
    return seed

def environment(jit, trace=False):
    e=dict(os.environ,LUMINO_LEGACY="0",LUMINO_VM="1",LUMINO_LVM_LOCAL="1",LUMINO_CLVS="1",
           LUMINO_LVM_JIT=str(jit),LUMINO_LVM_RAW="0")
    e.pop("LUMINO_LVM_RAW_TRACE",None)
    if trace:e["LUMINO_LVM_RAW_TRACE"]="1"
    return e

def execute(exe, path, jit, trace=False):
    return subprocess.run([str(exe),str(path)],env=environment(jit,trace),
                          capture_output=True,text=True,encoding="utf-8",timeout=120)

# OS peak working-set measurements: no third-party package required.
if os.name=="nt":
    class Counters(ctypes.Structure):
        _fields_=[("cb",ctypes.c_ulong),("PageFaultCount",ctypes.c_ulong),
                  ("PeakWorkingSetSize",ctypes.c_size_t),("WorkingSetSize",ctypes.c_size_t),
                  ("QuotaPeakPagedPoolUsage",ctypes.c_size_t),("QuotaPagedPoolUsage",ctypes.c_size_t),
                  ("QuotaPeakNonPagedPoolUsage",ctypes.c_size_t),("QuotaNonPagedPoolUsage",ctypes.c_size_t),
                  ("PagefileUsage",ctypes.c_size_t),("PeakPagefileUsage",ctypes.c_size_t),
                  ("PrivateUsage",ctypes.c_size_t)]
    def sample(proc):
        c=Counters();c.cb=ctypes.sizeof(c)
        if ctypes.windll.psapi.GetProcessMemoryInfo(ctypes.c_void_p(int(proc._handle)),
                                                     ctypes.byref(c),ctypes.sizeof(c)):
            return int(c.PeakWorkingSetSize)
        return 0
else:
    def sample(proc):
        try:
            values=Path(f"/proc/{proc.pid}/status").read_text().splitlines()
            for row in values:
                if row.startswith("VmHWM:"):
                    return int(row.split()[1])*1024
        except (OSError,ValueError):
            pass
        return 0

def measured(exe,path,jit,expected):
    t0=time.perf_counter()
    p=subprocess.Popen([str(exe),str(path)],env=environment(jit),stdout=subprocess.PIPE,stderr=subprocess.PIPE)
    peaks=[];stop=threading.Event()
    def observer():
        while not stop.is_set():
            peaks.append(sample(p));stop.wait(0.005)
    th=threading.Thread(target=observer,daemon=True);th.start()
    try:
        stdout,stderr=p.communicate(timeout=120)
    except subprocess.TimeoutExpired:
        p.kill();p.communicate();raise
    finally:
        stop.set();th.join(timeout=1)
    assert p.returncode==0,(p.returncode,stderr[-1000:])
    assert stdout.decode("utf-8").replace("\r\n","\n")==expected,(stdout[-300:],expected)
    peak=max(peaks,default=0)
    assert peak>0,"Could not measure process memory"
    return {"wall_ms":(time.perf_counter()-t0)*1000,"peak_rss_bytes":peak,"samples":len(peaks)}

statements=[];answers=[]
def add(call,answer):
    statements.append(f"Console.println({call})");answers.append(str(answer))

for i in range(260):
    n=RNG.randrange(0,100)
    seed=RNG.choice([RNG.randrange(-10**6,10**6),LIMIT,LIMIT-8,-2**63,-2**63+8,2**99,-2**98])
    k=i%len(DIVISORS);d=DIVISORS[k]
    add(f"const_calc_{k}({seed},{n})",sum((seed+j)%d+(seed+j)//d for j in range(n)))
    seed=RNG.randrange(0,65521)
    add(f"repeated({seed},{n})",oracle_work(seed,n))
    add(f"storage({seed},{n})",oracle_storage(seed,n))
    seed=RNG.choice([0,5,-11,LIMIT-2,-2**63+2,2**80])
    add(f"weights({seed},{n})",oracle_weight(seed,n))
# Positive 64-bit literals close to the domain boundaries and divisors.
for k,d in enumerate(DIVISORS):
    for x in [0,1,2,abs(d)-1,abs(d),min(LIMIT,abs(d)+1),LIMIT-1,LIMIT]:
        add(f"const_calc_{k}({x},2)",sum((x+j)%d+(x+j)//d for j in range(2)))
expected="\n".join(answers)+"\n"
report={"oracle_rows_per_mode":len(answers),"checks":[],"stress":{}}
with tempfile.TemporaryDirectory() as td:
    root=Path(td);source=root/"test.lmno"
    source.write_text(HEAD+"\n".join(statements),encoding="utf-8")
    def check(exe,path,jit,label):
        p=execute(exe,path,jit,trace=bool(jit))
        assert p.returncode==0,(label,p.returncode,p.stderr[-2000:])
        assert p.stdout==expected,(label,next(((a,b) for a,b in zip(p.stdout.splitlines(),answers) if a!=b),None),len(p.stdout.splitlines()))
        if jit:
            for name in ("repeated","storage","weights"):
                assert f"jit function {name} " in p.stderr,(label,name,"native path not observed")
            assert "jit function const_calc_" in p.stderr,(label,"constant arithmetic never executed natively")
        report["checks"].append({"mode":label,"rows":len(answers)})
    check(BASE,source,0,"stable-source")
    check(EXE,source,0,"candidate-source-off")
    check(EXE,source,1,"candidate-source-on")
    for fmt in (1,2):
        binary=root/f"test-{fmt}.lmc"
        subprocess.run([str(EXE),"--compile",str(source),"--format",str(fmt),"-o",str(binary)],
                       env=environment(0),check=True,timeout=120)
        check(EXE,binary,0,f"LMC{fmt}-off")
        check(EXE,binary,1,f"LMC{fmt}-on")
    # These invalid programs must fail through normal language diagnostics,
    # never via native access violation, illegal instruction, or signal.
    errors=[
        "function fail(x:(int);return:(int)):{var a:(int)=0 for(var i:(int)=0,i<10,i++) : {a+=(x+i)%0} return a}\nConsole.println(fail(1))",
        "function fail(x:(int);return:(int)):{var a:(int)=0 for(var i:(int)=0,i<10,i++) : {a+=(x+i)/%0} return a}\nConsole.println(fail(1))",
        "function fail(n:(int);return:(int)):{list a:(int)=[] for(var i:(int)=0,i<n,i++) : {a.append(i)} return a[n+1]}\nConsole.println(fail(5))",
    ]
    error_rows=0
    for idx,body in enumerate(errors):
        p=root/f"bad-{idx}.lmno"
        # Separate statements on distinct source lines, as the syntax requires.
        body=body.replace("var a:(int)=0 for","var a:(int)=0\nfor").replace("list a:(int)=[] for","list a:(int)=[]\nfor").replace("} return","}\nreturn")
        p.write_text("addm //Console//\nConsole.init()\n"+body,encoding="utf-8")
        stable=execute(BASE,p,0)
        assert stable.returncode==1 and "LuminoError" in stable.stderr,(idx,stable.returncode,stable.stderr)
        for jit in (0,1):
            candidate=execute(EXE,p,jit)
            assert candidate.returncode==stable.returncode and "LuminoError" in candidate.stderr,(idx,jit,candidate.returncode,candidate.stderr)
            # If a format/parser issue affected both versions, reject it as
            # insufficient evidence; require actual arithmetic/index diagnostic.
            assert any(word in candidate.stderr.lower() for word in ("zero","division","index","bound")),candidate.stderr
            error_rows+=1
    report["controlled_error_comparisons"]=error_rows
    # Thousands of fresh isolated calls (compile, dispatch, release), with
    # changing arguments and exact independent checksums, not a held result.
    n=5000
    stress=root/"stress.lmno"
    stress.write_text(HEAD+f"""
var total:(int)=0
for (var i:(int)=0,i<{n},i++):{{
    total+=repeated(i,101)
    total+=storage(i,19)
    total+=weights(i,3)
}}
Console.println(total)
""",encoding="utf-8")
    answer=str(sum(oracle_work(i,101)+oracle_storage(i,19)+oracle_weight(i,3) for i in range(n)))+"\n"
    report["stress"]["function_calls_per_run"]=3*n
    for label,exe,jit in [("stable",BASE,0),("candidate_off",EXE,0),("candidate_on",EXE,1)]:
        report["stress"][label]=measured(exe,stress,jit,answer)
    base_peak=report["stress"]["stable"]["peak_rss_bytes"]
    for label in ("candidate_off","candidate_on"):
        peak=report["stress"][label]["peak_rss_bytes"]
        assert peak <= base_peak*2+32*1024*1024 and peak < 256*1024*1024,(label,peak,base_peak)
REPORT.parent.mkdir(parents=True,exist_ok=True)
REPORT.write_text(json.dumps(report,indent=2),encoding="utf-8")
print(json.dumps(report,indent=2))
print("STRESS_OK",sum(x["rows"] for x in report["checks"]))
