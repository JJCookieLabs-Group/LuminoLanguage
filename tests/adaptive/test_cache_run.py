"""LMC2 cache correctness, isolation, validity and concurrent publication."""
import concurrent.futures
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import hashlib

engine = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(prefix="lumino-cache-") as tmp:
    root = Path(tmp) / "中文 space"
    root.mkdir()
    env = dict(os.environ, LUMINO_CACHE_DIR=str(root / "user-cache"), LUMINO_LEGACY="0")
    cache = root / "user-cache" / "adaptive-265"

    def run(*args, fail=False, extra=None):
        p = subprocess.run([str(engine), *map(str, args)], cwd=root, env=dict(env, **(extra or {})),
                           capture_output=True, encoding="utf-8", errors="replace", timeout=30)
        assert bool(p.returncode) == fail, (args, p.returncode, p.stdout, p.stderr)
        return p

    def files():
        return sorted(cache.glob("*.lmc"))

    main = root / "main.lmno"
    source = '''addm //Console, codeExtension, random//
#[Console, codeExtension, random]#.init()
function calc(n:(int);return:(int)):{
    var total:(int)=0
    for (var i:(int)=0,i<n,i++):{
        if (i%2==0):{total+=i}
    }
    return total
}
list a:(int)=[3,1,2]
a.sort()
a.append(7)
Console.println(calc(100),":",a,":",codeExtension.mode(),":",codeExtension.arg(0))
'''
    main.write_text(source, encoding="utf-8")
    oracle = run(main, "中文").stdout
    assert run(main, "--cached-run", "中文").stdout == oracle
    assert len(files()) == 1
    original = files()[0]
    before = original.stat().st_mtime_ns
    data = original.read_bytes()
    meta = original.with_suffix(".sha256")
    assert meta.read_text() == original.stem + "\n" + hashlib.sha256(data).hexdigest() + "\n"
    assert run("--verify", original).stdout.strip() == "LMC verified"
    assert run(main, "--cached-run", "中文").stdout == oracle
    assert original.stat().st_mtime_ns == before
    assert "Cache entries: 1" in run("--cache-info").stdout
    print("PASS miss, valid LMC2, hit (unchanged file), exact output/context")

    # An edited source must never execute stale bytecode; old cache remains independent.
    main.write_text(source.replace("calc(100)", "calc(102)"), encoding="utf-8")
    new_oracle = run(main, "中文").stdout
    assert new_oracle != oracle
    assert run(main, "--cached-run", "中文").stdout == new_oracle
    assert len(files()) == 2
    print("PASS edited source invalidates cache")

    main.write_text(source, encoding="utf-8")
    assert run(main, "--cached-run", "中文", extra={"LUMINO_VM": "0"}).stdout == oracle
    assert len(files()) == 3
    assert run(main, "--cached-run", "中文", extra={"LUMINO_LEGACY": "1"}).stdout == oracle
    assert len(files()) == 4
    print("PASS compiler/syntax switches invalidate independently")

    # Cache corruption and valid-but-swapped LMC must rebuild without consuming bad bytecode.
    original.write_bytes(b"corrupted")
    assert run(main, "--cached-run", "中文").stdout == oracle
    assert original.read_bytes() == data
    other = next(f for f in files() if f != original and f.read_bytes() != data)
    original.write_bytes(other.read_bytes())
    assert run(main, "--cached-run", "中文").stdout == oracle
    assert original.read_bytes() == data
    meta.unlink()
    assert run(main, "--cached-run", "中文").stdout == oracle and meta.exists()
    print("PASS truncated, swapped, or missing metadata recovery")

    # Invalid syntax must never be treated as a hit or execute side effects.
    bad = root / "bad.lmno"
    bad.write_text('from #Console# use {println("must not print")}\nvar x:(int)=\n', encoding="utf-8")
    n = len(files())
    result=run(bad,"--cached-run",fail=True)
    assert "must not print" not in result.stdout and len(files())==n
    print("PASS syntax errors and their side effects unchanged")

    # No compile-time module linking: dependencies always resolve fresh.
    mod = root / "mylib.lmno"
    client = root / "client.lmno"
    mod.write_text('function answer(;return:(int)):{return 10}\n', encoding="utf-8")
    client.write_text('addm //Console, mylib//\n#[Console, mylib]#.init()\nConsole.println(mylib.answer())\n', encoding="utf-8")
    assert run(client,"--cached-run").stdout.strip()=="10"
    prev=set(files())
    mod.write_text('function answer(;return:(int)):{return 20}\n', encoding="utf-8")
    assert run(client,"--cached-run").stdout.strip()=="20"
    assert set(files())==prev
    print("PASS source module changes take effect on cached root program")

    # Same source from a different directory must use the current source path and module lookup.
    child=root/"other";child.mkdir()
    (child/"mylib.lmno").write_text('function answer(;return:(int)):{return 30}\n',encoding="utf-8")
    (child/"client.lmno").write_bytes(client.read_bytes())
    assert run(child/"client.lmno","--cached-run").stdout.strip()=="30"
    print("PASS cached root remains location-independent")

    # Flags must not leak into program argv; explicit delimiter restores reserved args.
    assert run(main,"--cached-run","--","--cached-run").stdout == run(main,"--","--cached-run").stdout
    run(main,"--cached-run","--cached-run","中文",fail=True)
    run("check",main,"--cached-run",fail=True)
    run(original,"--cached-run",fail=True)
    print("PASS runtime argv delimiter and incompatible flags")

    # Concurrent identical writers must never publish a partial artifact.
    run("--cache-clear")
    untouched=cache/"unrelated.txt";untouched.write_text("keep")
    jobs=12
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        results=list(pool.map(lambda _:run(main,"--cached-run","中文").stdout,range(jobs)))
    assert results==[oracle]*jobs and len(files())==1
    assert run("--verify",files()[0]).stdout.strip()=="LMC verified"
    assert not list(cache.glob("*.tmp-*"))
    assert run(main,"--cached-run","中文").stdout==oracle
    run("--cache-clear")
    assert untouched.read_text()=="keep" and not files() and not list(cache.glob("*.sha256"))
    print("PASS concurrent publication, atomic cleanup, cache-clear scope")

    # Fallback if cache storage is unavailable or redirected to a symlink.
    blocked=root/"blocked";blocked.write_text("unchanged")
    assert run(main,"--cached-run","中文",extra={"LUMINO_CACHE_DIR":str(blocked)}).stdout==oracle
    assert blocked.read_text()=="unchanged"
    if os.name!="nt":
        evil=root/"evil";evil.mkdir()
        link=root/"linked";link.mkdir()
        (link/"adaptive-265").symlink_to(evil,target_is_directory=True)
        assert run(main,"--cached-run","中文",extra={"LUMINO_CACHE_DIR":str(link)}).stdout==oracle and not list(evil.iterdir())
        run("--cache-clear",extra={"LUMINO_CACHE_DIR":str(link)},fail=True)
        cache.chmod(0o755)
        assert run(main,"--cached-run","中文").stdout==oracle and not files()
        cache.chmod(0o700)
    print("PASS inaccessible/unsafe directory fallback")
print("ADAPTIVE_CACHE_RUN_OK")
