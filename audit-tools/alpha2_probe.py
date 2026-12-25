from pathlib import Path
import collections, json, os, random, subprocess, sys, tempfile, time
exe = Path(sys.argv[1]).resolve()
out = Path(sys.argv[2]).resolve()
out.mkdir(parents=True, exist_ok=True)
cases = []
header = 'addm //Console, multitasks, time//\n#[Console, multitasks, time]#.init()\n'
def add(name, src, *, pre=header, expected=None, reject=None, repeats=1, files=None, stdin=""):
    cases.append(dict(name=name,src=pre+src,expected=expected,reject=reject,repeats=repeats,files=files or {},stdin=stdin))

add("snapshot_at_creation", '''
var root_value:(int)=10
list data:(int)=[1,2]
function work(list v:(int); return:(int)):{
    v.append(9)
    return root_value*100+data.len()*10+v.len()
}
var id:(int)=multitasks.thread(work,(data.copy(),))
root_value=20
data.append(3)
multitasks.start(id)
multitasks.join(id)
assert(multitasks.result(id)==1023)
assert(data==[1,2,3])
multitasks.release(id)
''')
add("alias_snapshot", '''
list data:(int)=[1,2]
var alias:(lst)=data
function work(list v:(int); return:(int)):{
    v.append(9)
    return data.len()*100+alias.len()*10+v.len()
}
var id:(int)=multitasks.thread(work,(data,))
multitasks.start(id)
multitasks.join(id)
assert(multitasks.result(id)==333)
assert(data==[1,2] AND alias==[1,2])
''')
add("lifecycle_and_invalid_ids", '''
function delay(; return:(int)):{time.sleep(0.15) return 7}
var id:(int)=multitasks.thread(delay,())
var errs:(int)=0
try:{multitasks.result(id)}except():{errs++}
try:{multitasks.join(id)}except():{errs++}
try:{multitasks.status(-1)}except():{errs++}
multitasks.start(id)
try:{multitasks.start(id)}except():{errs++}
assert(NOT multitasks.stop(id))
multitasks.join(id)
multitasks.join(id)
assert(multitasks.result(id)==7 AND multitasks.status(id)=="DONE")
multitasks.release(id)
try:{multitasks.result(id)}except():{errs++}
var next:(int)=multitasks.thread(delay,())
assert(next>id)
assert(multitasks.stop(next))
try:{multitasks.start(next)}except():{errs++}
multitasks.release(next)
assert(errs==6)
''',repeats=3)
add("task_table_limit_and_reuse", '''
function work(; return:(int)):{return 1}
var first:(int)=multitasks.thread(work,())
for(var i:(int)=1,i<1024,i++):{multitasks.thread(work,())}
var caught:(bool)=FALSE
try:{multitasks.thread(work,())}except():{caught=TRUE}
assert(caught)
multitasks.release(first)
var next:(int)=multitasks.thread(work,())
assert(next>1024)
multitasks.start(next)
multitasks.join(next)
assert(multitasks.result(next)==1)
multitasks.release(next)
''')
add("worker_failure_isolation", '''
function bad(; return:(int)):{raise("test failure") return 0}
function nested(; return:(int)):{return multitasks.thread(bad,())}
function good(n:(int); return:(int)):{return n*n}
var a:(int)=multitasks.thread(bad,())
var b:(int)=multitasks.thread(nested,())
var c:(int)=multitasks.thread(good,(12,))
multitasks.start(a)
multitasks.start(b)
multitasks.start(c)
multitasks.joinAll()
assert(multitasks.status(a)=="FAILED" AND multitasks.status(b)=="FAILED")
assert(multitasks.getError(a).contains("test failure"))
assert(multitasks.getError(b).contains("nested"))
assert(multitasks.result(c)==144)
var caught:(bool)=FALSE
try:{multitasks.result(a)}except():{caught=TRUE}
assert(caught)
''')
add("stress_64_threads_5_waves", '''
function work(n:(int); return:(int)):{
    var s:(int)=0
    for(var j:(int)=0,j<1000,j++):{s+=j+n}
    return s
}
for(var w:(int)=0,w<5,w++):{
    list ids:(int)=[]
    for(var i:(int)=0,i<64,i++):{
        var id:(int)=multitasks.thread(work,(i+w,))
        ids.append(id)
        multitasks.start(id)
    }
    multitasks.joinAll()
    for(var i:(int)=0,i<64,i++):{
        assert(multitasks.result(ids[i])==499500+1000*(i+w))
        multitasks.release(ids[i])
    }
    assert(multitasks.active().len()==0)
}
''',repeats=3)
add("exit_joins_workers", '''
function work(; return:(int)):{time.sleep(0.05) Console.println("WORKER_DONE") return 1}
var id:(int)=multitasks.thread(work,())
multitasks.start(id)
''',expected="WORKER_DONE\n",repeats=3)
add("console_parallel_atomic_lines", '''
function work(n:(int); return:(int)):{Console.println("worker:",n) return n}
list ids:(int)=[]
for(var i:(int)=0,i<32,i++):{
    var id:(int)=multitasks.thread(work,(i,))
    ids.append(id)
    multitasks.start(id)
}
multitasks.joinAll()
''',expected=[f"worker:{i}" for i in range(32)],repeats=3)
add("unicode_bigint_and_return_copy", '''
function work(n:(int), s:(string); return:(lst)):{return [n+1,s]}
var id:(int)=multitasks.thread(work,(9223372036854775807,"中文 é 🌟"))
multitasks.start(id)
multitasks.join(id)
var r:(lst)=multitasks.result(id)
assert(r[0]==9223372036854775808 AND r[1]=="中文 é 🌟")
r.append(0)
assert(multitasks.result(id).len()==2)
''')
add("console_input_worker_rejected", '''
function worker(; return:(string)):{return Console.question("blocked")}
var id:(int)=multitasks.thread(worker,())
multitasks.start(id)
multitasks.joinAll()
assert(multitasks.status(id)=="FAILED")
assert(multitasks.getError(id).contains("console input"))
''')
add("console_formats_and_utf8", r'''
Console.printf("%s|%04d|%.2f|%x|%%|%b\n","中文 é",7,1.25,255,TRUE)
Console.println("fin")
''',pre="addm //Console//\nConsole.init()\n",expected="中文 é|0007|1.25|ff|%|TRUE\nfin\n")
add("legacy_disabled", 'addm //lumlan//\nlumlan.init()\n',pre="",reject="lumlan")
add("reserved_parameter", "function f(return:(int); return:(int)):{return 1}\n",pre="",reject="reserved identifier")
add("inheritance_without_constructor", '''
class Base:{
    var x:(int)=0
    function init(n:(int); return:(VOID)):{self.x=n}
    function value(; return:(int)):{return self.x}
}
class Child extends Base:{
    function value(; return:(int)):{return super.value()+1}
}
dynamique a=Child(41)
dynamique b=Child(1)
assert(a.value()==42 AND b.value()==2 AND a.x==41)
''',pre="")
files={"a.lmno":'''addm //pkgExtension// as //pe//
pe.init()
pe.defin("中文 é",(),return:(int)):{return 42}
pe.defin("_secret",(),return:(int)):{return 99}
'''}
add("extension_alias_private_unicode", '''
addm //a, pkgExtension//
#[a,pkgExtension]#.init()
dynamique bound=a.pe
assert(bound.method("中文 é",())==42)
var errors:(int)=0
try:{bound.method("_secret",())}except():{errors++}
try:{bound.method("missing",())}except():{errors++}
assert(errors==2)
''',pre="",files=files)
# Seeded arithmetic differential oracle against Python for unambiguous integer operations.
rng=random.Random(2602)
lines=[]
for i in range(100):
    a,b=rng.randint(-10**8,10**8),rng.randint(-10**8,10**8)
    for op,expected in [("+",a+b),("-",a-b),("*",a*b)]:
        lines.append(f"assert(({a}){op}({b})==({expected}))")
add("integer_oracle_300_assertions","\n".join(lines)+"\n",pre="")

results=[]
for case in cases:
    for mode in ("1","0"):
        for trial in range(1,case["repeats"]+1):
            name=case["name"]; key=f"{name}-{mode}-{trial}"; started=time.monotonic()
            with tempfile.TemporaryDirectory() as d:
                d=Path(d); src=d/"test.lmno"; src.write_text(case["src"],encoding="utf-8")
                for fname,body in case["files"].items(): (d/fname).write_text(body,encoding="utf-8")
                env=dict(os.environ,LUMINO_LEGACY="0",LUMINO_VM=mode)
                try:
                    p=subprocess.run([str(exe),str(src)],cwd=d,env=env,input=case["stdin"],encoding="utf-8",errors="replace",capture_output=True,timeout=25)
                    stdout,stderr=p.stdout,p.stderr
                    if case["reject"] is not None:
                        ok=p.returncode>0 and case["reject"].lower() in (stdout+stderr).lower()
                    else:
                        ok=p.returncode==0
                        if isinstance(case["expected"],list): ok=ok and collections.Counter(stdout.splitlines())==collections.Counter(case["expected"])
                        elif case["expected"] is not None: ok=ok and stdout==case["expected"]
                    status="PASS" if ok else "FAIL"
                    rc=p.returncode
                except subprocess.TimeoutExpired as e:
                    status="TIMEOUT";rc=None;stdout=str(e.stdout or "");stderr=str(e.stderr or "")
                row=dict(case=name,mode="optimized" if mode=="1" else "generic",trial=trial,status=status,exit_code=rc,seconds=round(time.monotonic()-started,4),stdout=stdout,stderr=stderr)
                results.append(row)
                print(f"{key}: {status} ({row['seconds']}s) {stderr[:350] if status!='PASS' else ''}",flush=True)
                if status!="PASS":
                    repro=out/key;repro.mkdir(exist_ok=True)
                    (repro/"test.lmno").write_text(case["src"],encoding="utf-8")
                    for fname,body in case["files"].items(): (repro/fname).write_text(body,encoding="utf-8")
                (out/"results.json").write_text(json.dumps(results,ensure_ascii=False,indent=2),encoding="utf-8")
counts=collections.Counter(r["status"] for r in results)
(out/"summary.json").write_text(json.dumps(dict(counts=counts,total=len(results)),indent=2))
print("AUDIT_COMPLETE",json.dumps(counts),flush=True)
sys.exit(1 if any(r["status"]!="PASS" for r in results) else 0)
