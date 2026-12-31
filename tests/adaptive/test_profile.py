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
    def run(*opts, fail=False, extra=None):
        p=subprocess.run([str(engine),str(src),*opts],env=dict(env,**(extra or {})),
                         capture_output=True,encoding="utf-8",errors="replace",timeout=30)
        assert bool(p.returncode)==fail,(opts,p.returncode,p.stdout,p.stderr)
        return p
    def profile(*opts, mode, hit=None, fail=False, extra=None):
        p=run(*opts,"--profile-json","--","arg",fail=fail,extra=extra)
        stats=json.loads(p.stderr.splitlines()[-1])
        assert stats["mode"]==mode and stats["exit_code"]==p.returncode
        for key in ("startup_ms","compile_or_load_ms","execution_ms","runtime_init_ms","total_since_main_ms","measurement_overhead_ms"):
            assert isinstance(stats[key],(int,float)) and stats[key]>=0,(key,stats)
        assert stats["peak_rss_bytes"] is None or stats["peak_rss_bytes"]>0
        assert stats["cache_hit"]==hit
        assert stats["object_constructions"]["values"]>=0
        assert stats["observed_function_calls"]==sum(x["calls"] for x in stats["functions"])
        if not fail:
            assert stats["bytecode_bytes"]>24
            assert stats["generic_instructions"]>0
            assert stats["object_constructions"]["values"]>0
            assert any(x["name"]=="f" and x["calls"]>=1 for x in stats["functions"]),stats
        return p,stats
    expected=run("arg").stdout
    for vm,local in (("0","0"),("1","0"),("1","1")):
        p,stats=profile(mode="normal",extra={"LUMINO_VM":vm,"LUMINO_LVM_LOCAL":local})
        assert p.stdout==expected
    p,stats=profile("--cache-run",mode="cache",hit=False)
    assert p.stdout==expected
    p,stats=profile("--cache-run",mode="cache",hit=True)
    assert p.stdout==expected
    p,stats=profile("--disk-run",mode="disk")
    assert p.stdout==expected
    p=run("--profile","arg")
    assert p.stdout==expected and "Peak RSS" in p.stderr and "Compilation or bytecode load" in p.stderr
    run("--profile","--profile-json","arg",fail=True)
    print("PASS JSON/text, all VM modes, cache miss/hit, mapped disk, unchanged argv/stdout")
    src.write_text('exit(7)\n',encoding="utf-8")
    p,stats=profile(mode="normal",fail=True)
    assert p.returncode==7
    src.write_text('var x:(int)=\n',encoding="utf-8")
    p,stats=profile(mode="normal",fail=True)
    assert p.returncode==1 and "LuminoError:" in p.stderr
    print("PASS profile emitted on early exit and syntax error")
print("ADAPTIVE_PROFILE_OK")
