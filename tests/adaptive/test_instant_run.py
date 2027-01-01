"""Instant Run must parse a real token stream and preserve complete statements."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import json

engine=Path(sys.argv[1]).resolve()
repo=Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory(prefix="lm-instant-") as tmp:
    root=Path(tmp)/"中文"
    root.mkdir()
    env=dict(os.environ,LUMINO_LEGACY="0")
    src=root/"stream.lmno"
    def run(file,*args,extra=None,profile=False):
        p=subprocess.run(([str(engine),"profile","--json",str(file),*args] if profile else [str(engine),str(file),*args]),cwd=root,env=dict(env,**(extra or {})),
                         capture_output=True,encoding="utf-8",errors="replace",timeout=30)
        return p.returncode,p.stdout,p.stderr
    def parity(file,args=(),extra=None):
        a=run(file,*args,extra=extra);b=run(file,"--progressive-run",*args,extra=extra)
        assert a==b,(file,a,b)
        assert a[0]==0,(file,a)
        return a
    src.write_bytes(b"\xef\xbb\xbf"+'''^ multi-line
comment with { " etc ^
addm //Console,
codeExtension//
#[Console, codeExtension]#.init()
var x:(int)=1
+ 2
if (x==3):{
    x+=7
}
else():{x=0}
function f(n:(int);return:(int)):{
    var total:(int)=0
    for (var i:(int)=0,i<n,i++):{
        if(i%2==0):{total+=i}
    }
    return total
}
list a:(int)=[3,2,1]
a
.sort()
a.append(f(
    10
))
Console.println(x,":",a,":",codeExtension.arg(0),":",codeExtension.mode())
Console.println("你好 🌟 café")
'''.encode())
    for vm,local in (("0","0"),("1","0"),("1","1")):
        result=parity(src,("中文",),{"LUMINO_VM":vm,"LUMINO_LVM_LOCAL":local})
        assert "source" in result[1] and "你好" in result[1]
    print("PASS BOM, comments, multiline imports, operators, else, loops, methods, args, Unicode")
    src.write_text('from #Console# use {println("first")};\nvar missing:(int)=\n',encoding="utf-8")
    a=run(src);b=run(src,"--progressive-run")
    assert a[0]!=0 and b[0]!=0 and a[1]=="" and b[1].strip()=="first",(a,b)
    # Error coordinates stay identical even after previous source is released.
    assert a[2]==b[2],(a,b)
    src.write_text('from #Console# use {println("first")};\n@\n',encoding="utf-8")
    a=run(src);b=run(src,"--progressive-run")
    assert a[0]!=0 and b[0]!=0 and a[1]=="" and b[1].strip()=="first" and a[2]==b[2],(a,b)
    print("PASS truly progressive execution before later syntax and lexical errors")

    src.write_text('var x:(int)=0\n'+("x+=1;\n"*20000)+'from #Console# use {println(x)}\n',encoding="utf-8")
    assert parity(src)[1].strip()=="20000"
    a=run(src,"--progressive-run",profile=True)
    stats=json.loads(a[2].splitlines()[-1]);assert a[0]==0 and a[1].strip()=="20000" and stats["mode"]=="progressive" and stats["streamed_statements"]==20002 and stats["peak_top_level_statement_instructions"]>0
    for flag in ("--cached-run","--disk-cache","--progressive-run"):
        assert run(src,"--progressive-run",flag)[0]!=0
    print("PASS 20 000 statements, profiling combination, contradictory flags")
    mod=root/"mylib.lmno"
    mod.write_text('function answer(;return:(int)):{return 73}\n',encoding="utf-8")
    src.write_text('addm //Console, mylib//\n#[Console, mylib]#.init()\nConsole.println(mylib.answer())\n',encoding="utf-8")
    assert parity(src)[1].strip()=="73"
    if os.name!="nt":
        # A producer deliberately withholds the rest of the source until the
        # first statement has executed. Full-buffer reading would deadlock.
        import threading
        import queue
        fifo=root/"streaming.lmno";os.mkfifo(fifo)
        permit=threading.Event()
        child=subprocess.Popen([str(engine),str(fifo),"--progressive-run"],cwd=root,env=env,
                               stdout=subprocess.PIPE,stderr=subprocess.PIPE,encoding="utf-8")
        def produce():
            with fifo.open("w",encoding="utf-8") as f:
                f.write('from #Console# use {println("first")};\n');f.flush()
                if permit.wait(8):f.write('from #Console# use {println("second")};\n');f.flush()
        writer=threading.Thread(target=produce,daemon=True);writer.start()
        # Read actual bytes, not a platform-specific readiness notification.
        # Kqueue may deliver a spurious/empty event on a pipe on macOS.
        first=queue.Queue(maxsize=1)
        reader=threading.Thread(target=lambda:first.put(child.stdout.readline()),daemon=True);reader.start()
        try:
            try:line=first.get(timeout=5)
            except queue.Empty:raise AssertionError("Instant Run waited for EOF instead of executing") from None
            assert line.strip()=="first",repr(line)
            reader.join(timeout=1)
            permit.set();out,err=child.communicate(timeout=10)
            assert child.returncode==0 and out.strip()=="second",(out,err)
        finally:
            permit.set()
            if child.poll() is None:child.kill()
            reader.join(timeout=2)
            if child.poll() is None:child.wait(timeout=5)
            writer.join(timeout=10)
        print("PASS FIFO first execution before the source producer closes")
    # Historical and current deterministic programs (same corpus as Disk Run).
    names=("core","tuples","relaxed_function_args","explicit_control_defaults",
           "declaration_shortcuts","collection_shortcuts","clvs_collections","fixed_tuples",
           "compact_lce","conversions","smanip","smanip_encode","vm","lvs","lvs_unified",
           "lvm2","full_lvm","lvm_arithmetic","lvm_optimizations","lvm_specialized_calls","lvm_tight",
           "adt_dict","qma","beta2_arithmetic","rc1_optimizations","rc2_optimizations",
           "rc4_optimizations","generic_phase1_values","generic_phase2_frames","generic_phase3_calls",
           "generic_phase4_counted","generic_phase4_generic","generic_phase5_flow","generic_phase5_return",
           "generic_phase6_accumulate","generic_phase6_count_set","generic_phase6_frame",
           "generic_phase6_frame_search","generic_phase6_pipeline","generic_phase6_remainder",
           "generic_phase6_search","generic_phase7_class","generic_phase7_class_args","generic_phase7_rank")
    count=0
    for mode in ("0","1"):
        parity(repo/"tests/native/multitasks.lmno",extra={"LUMINO_LEGACY":"0","LUMINO_VM":mode});count+=1
    for name in names:
        program=repo/"tests/native"/(name+".lmno")
        for extra in ({"LUMINO_VM":"0","LUMINO_LVM_LOCAL":"0"},{"LUMINO_VM":"1","LUMINO_LVM_LOCAL":"1"}):
            parity(program,extra=dict(extra,LUMINO_LEGACY="0" if name.startswith("generic_phase") else "1"));count+=1
    print(f"PASS {count} original source vs streaming differential executions")
print("ADAPTIVE_INSTANT_RUN_OK")
