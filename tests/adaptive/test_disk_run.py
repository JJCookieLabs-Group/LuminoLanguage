"""Disk-backed canonical LMC2 execution, parity, temporary-file cleanup."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

engine=Path(sys.argv[1]).resolve()
repo=Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory(prefix="lumino-disk-") as tmp:
    root=Path(tmp)/"中文 space"
    root.mkdir()
    temp=root/"temp"
    temp.mkdir()
    env=dict(os.environ,LUMINO_LEGACY="0",LUMINO_DISK_TEMP_DIR=str(temp))
    def run(*args, extra=None):
        p=subprocess.run([str(engine),*map(str,args)],cwd=root,env=dict(env,**(extra or {})),
                         capture_output=True,encoding="utf-8",errors="replace",timeout=30)
        assert not list(temp.iterdir()),("temporary disk LMC leaked",list(temp.iterdir()))
        return p.returncode,p.stdout,p.stderr
    def parity(src,opts=(),extra=None):
        normal=run(src,*opts,extra=extra)
        disk=run(src,"--disk-cache",*opts,extra=extra)
        assert normal==disk,(src,normal,disk)
        assert normal[0]==0,(src,normal)
        return normal
    main=root/"program.lmno"
    main.write_text('''addm //Console, codeExtension//
#[Console, codeExtension]#.init()
var flag:(bool)=FALSE AND (1/0==0)
function f(n:(int);return:(int)):{
    var total:(int)=0
    for (var i:(int)=0,i<n,i++):{
        if (i%2==0 OR i==1):{total+=i}
    }
    return total
}
list a:(int)=[3,2,1]
a.sort()
a.append(f(10))
Console.println(a)
Console.println(123456789012345678901234567890)
Console.println("你好 🌟 café")
Console.println(codeExtension.mode(),":",codeExtension.arg(0))
''',encoding="utf-8")
    oracle=parity(main,("中文",))
    assert "source:中文" in oracle[1]
    parity(main,("中文",),{"LUMINO_VM":"0"})
    parity(main,("中文",),{"LUMINO_VM":"1","LUMINO_LVM_LOCAL":"0"})
    print("PASS mapped pools, root jumps, loops, BigInt, Unicode, argv, all VM modes")

    # Complete source syntax is validated before any execution in Disk Run.
    bad=root/"bad.lmno"
    bad.write_text('from #Console# use {println("must not print")}\nvar x:(int)=\n',encoding="utf-8")
    n=run(bad);d=run(bad,"--disk-cache")
    assert n==d and d[0]!=0 and "must not print" not in d[1]
    # Exit and unhandled runtime exceptions close mapped temporary files.
    for snippet in ('exit(7)','raise("disk error")','var a:(int)=1/0'):
        bad.write_text('from #Console# use {println("before")}\n'+snippet+'\n',encoding="utf-8")
        n=run(bad);d=run(bad,"--disk-cache")
        assert n==d and d[0]!=0,(snippet,n,d)
    print("PASS late syntax error, runtime error, exit cleanup")

    # Thousands of statements on one line and ordinary multi-import syntax.
    many=root/"many.lmno"
    many.write_text("addm //Console, math//;#[Console, math]#.init();var total:(int)=0;\n"+
                    ''.join("total+=1;\n" for _ in range(3000))+'Console.println(total, " ", math.sqrt(9))\n',encoding="utf-8")
    fields=parity(many)[1].split()
    assert fields[0]=="3000" and float(fields[-1])==3.0
    print("PASS 3000 complete statements streamed")
    # Module paths must still resolve from the initial .lmno, not from disk storage.
    mod=root/"mylib.lmno";mod.write_text('function answer(;return:(int)):{return 73}\n',encoding="utf-8")
    client=root/"client.lmno"
    client.write_text('addm //Console, mylib//\n#[Console, mylib]#.init()\nConsole.println(mylib.answer())\n',encoding="utf-8")
    assert parity(client)[1].strip()=="73"
    assert run(main,"--disk-cache","--cached-run")[0]!=0
    assert run(main,"--disk-cache","--disk-cache")[0]!=0
    assert run("check",main,"--disk-cache")[0]!=0
    notdir=root/"notdir";notdir.write_text("keep")
    assert run(main,"--disk-cache","中文",extra={"LUMINO_DISK_TEMP_DIR":str(notdir)})[0]!=0
    assert notdir.read_text()=="keep"
    print("PASS modules, conflicts, failed temp creation")

    # Existing deterministic regression programs exercise structured bytecode,
    # classes, closures, collections, worker snapshots, typed loops and LMC plans.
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
        src=repo/"tests/native"/(name+".lmno")
        for extra in ({"LUMINO_VM":"0","LUMINO_LVM_LOCAL":"0"},{"LUMINO_VM":"1","LUMINO_LVM_LOCAL":"1"}):
            parity(src,extra=dict(extra,LUMINO_LEGACY="0" if name.startswith("generic_phase") else "1"));count+=1
    print(f"PASS {count} original source vs mapped differential executions")
print("ADAPTIVE_DISK_RUN_OK")
