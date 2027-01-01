"""Profile emits real diagnostic data on stderr without changing stdout."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

engine=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(prefix="lm-profile-") as tmp:
    root=Path(tmp)/"中文"
    root.mkdir()
    env=dict(os.environ,LUMINO_LEGACY="0",LUMINO_CACHE_DIR=str(root/"cache"),LUMINO_DISK_TEMP_DIR=str(root))
    src=root/"profile.lmno"
    src.write_text('''addm //Console, codeExtension//
#[Console, codeExtension]#.init()
function f(n:(int);return:(int)):{return n+1}
var x:(int)=f(5)
Console.println(x,":",codeExtension.arg(0),":",codeExtension.mode())
''',encoding="utf-8")
    def run(*opts, fail=False, extra=None, diagnostic=None):
        p=subprocess.run([str(engine),*(["profile","--json"] if diagnostic=="json" else ["profile"] if diagnostic=="text" else []),str(src),*opts],env=dict(env,**(extra or {})),
                         capture_output=True,encoding="utf-8",errors="replace",timeout=30)
        assert bool(p.returncode)==fail,(opts,p.returncode,p.stdout,p.stderr)
        return p
    def profile(*opts, mode, hit=None, fail=False, extra=None, expected_function="f"):
        p=run(*opts,"--","arg",fail=fail,extra=extra,diagnostic="json")
        stats=json.loads(p.stderr.splitlines()[-1])
        assert stats["mode"]==mode and stats["exit_code"]==p.returncode
        for key in ("startup_ms","compile_or_load_ms","execution_ms","runtime_init_ms","total_since_main_ms","measurement_overhead_ms"):
            assert isinstance(stats[key],(int,float)) and stats[key]>=0,(key,stats)
        assert stats["peak_rss_bytes"] is None or stats["peak_rss_bytes"]>0
        assert stats["cache_hit"]==hit
        assert stats["object_constructions"]["values"]>=0
        assert stats["observed_function_calls"]==sum(x["calls"] for x in stats["functions"])
        assert "final_rss_bytes" in stats and "not retained heap" in stats["memory_metric"]
        assert sum(x["count"] for x in stats["allocations_by_type"]) <= stats["object_constructions"]["values"]
        assert all(x["count"]>0 and x["shallow_bytes"]>=x["count"] for x in stats["allocations_by_type"])
        assert [x["shallow_bytes"] for x in stats["allocations_by_type"]]==sorted((x["shallow_bytes"] for x in stats["allocations_by_type"]),reverse=True)
        for f in stats["functions"]:
            assert 0<=f["self_ms"]<=f["inclusive_ms"]+0.000001
            assert 0<=f["min_ms"]<=f["mean_ms"]+0.000001<=f["max_ms"]+0.000002
            for key in ("boxed_allocations","shallow_bytes"):
                assert 0<=f["self_"+key]<=f["inclusive_"+key]
        assert [x["self_ms"] for x in stats["functions"]]==sorted((x["self_ms"] for x in stats["functions"]),reverse=True)
        if not fail:
            assert stats["bytecode_bytes"]>24
            assert stats["root_memory_snapshot_status"]=="complete",stats
            assert stats["root_scope_estimated_bytes"]+sum(x["estimated_bytes"] for x in stats["root_estimated_bytes_by_type"])==stats["root_managed_estimated_bytes"]
            assert stats["generic_instructions"]>0
            assert stats["object_constructions"]["values"]>0
            assert any(x["name"]==expected_function and x["calls"]>=1 for x in stats["functions"]),stats
        return p,stats
    expected=run("arg").stdout
    for vm,local in (("0","0"),("1","0"),("1","1")):
        p,stats=profile(mode="normal",extra={"LUMINO_VM":vm,"LUMINO_LVM_LOCAL":local})
        assert p.stdout==expected
    p,stats=profile("--disk-cache",mode="disk")
    assert p.stdout==expected
    p=run("arg",diagnostic="text")
    assert p.stdout==expected and "Peak RSS" in p.stderr and "Compilation or bytecode load" in p.stderr
    run("--profile","arg",fail=True,diagnostic="json")
    print("PASS JSON/text, all VM modes, mapped disk, unchanged argv/stdout")
    # Force observed ordinary nested calls; compare exact allocation attribution.
    src.write_text("""addm //Console//
Console.init()
function child(n:(int);return:(lst)):{
    list items:(any)=[n,"hello",n+1]
    return items
}
function parent(n:(int);return:(lst)):{
    var result:(lst)=child(n)
    result.append("world")
    return result
}
var kept:(lst)=parent(10)
var large:(string)="abc"*100000
Console.println(kept)
""",encoding="utf-8")
    p,stats=profile(mode="normal",extra={"LUMINO_VM":"0","LUMINO_LVM_LOCAL":"0"},expected_function="child")
    assert p.stdout.strip()=="[10, hello, 11, world]",p.stdout
    f={x["name"]:x for x in stats["functions"]}
    assert f["child"]["calls"]==f["parent"]["calls"]==1,f
    assert f["child"]["self_boxed_allocations"]>0
    assert f["parent"]["inclusive_boxed_allocations"]>=f["child"]["inclusive_boxed_allocations"]
    assert f["parent"]["inclusive_ms"]>=f["child"]["inclusive_ms"]
    assert f["parent"]["inclusive_shallow_bytes"]>=f["child"]["inclusive_shallow_bytes"]>0
    assert {"string","list"}.issubset({x["type"] for x in stats["allocations_by_type"]})
    retained={x["type"]:x["estimated_bytes"] for x in stats["root_estimated_bytes_by_type"]}
    assert retained["string"]>=300000 and retained["list"]>0,retained
    for old in ("--cache-run","--disk-run","--instant-run","--cached-run","--incremental-run","--lazy-run","--profile","--profile-json"):
        assert "obsolete run option" in run(old,fail=True).stderr
    print("PASS self/inclusive timing, per-type boxed allocation traffic and removed flags")
    src.write_text('exit(7)\n',encoding="utf-8")
    p,stats=profile(mode="normal",fail=True)
    assert p.returncode==7
    src.write_text('var x:(int)=\n',encoding="utf-8")
    p,stats=profile(mode="normal",fail=True)
    assert p.returncode==1 and "LuminoError:" in p.stderr
    print("PASS profile emitted on early exit and syntax error")
print("ADAPTIVE_PROFILE_OK")
