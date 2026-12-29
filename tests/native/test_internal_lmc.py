"""Internal LMC package layout, source-free imports, integrity and compatibility."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

engine = Path(sys.argv[1]).resolve()
modules = "Console codeExtension math random time filemgr OS systcm smanip rescon multitasks lumlan".split()
with tempfile.TemporaryDirectory(prefix="lumino-internal-") as tmp:
    root = Path(tmp)
    exe = root / engine.name
    shutil.copy2(engine, exe)
    for dll in engine.parent.glob("*.dll"):
        shutil.copy2(dll, root / dll.name)
    packages = root / "packages" / "int"

    def run(*args, fail=False, legacy=False, vm="1"):
        p = subprocess.run([str(exe), *map(str, args)], cwd=root,
                           env=dict(os.environ, LUMINO_LEGACY="1" if legacy else "0", LUMINO_VM=vm),
                           capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=30)
        assert bool(p.returncode) == fail, (args, p.returncode, p.stdout, p.stderr)
        return p.stdout, p.stderr

    def script(name, code, **kw):
        file = root / (name + ".lmno")
        file.write_text(code, encoding="utf-8")
        return run(file, **kw)

    script("standalone", "addm //math//\nmath.init()\nassert(math.sqrt(81)==9)\n")
    run("--compile-internals", packages)
    assert (packages / ".lmc-layout").is_file()
    def pkg(name):
        return packages / name / (name + ".lmc")
    before = {name: pkg(name).read_bytes() for name in modules}
    assert len(list(packages.rglob("*.lmc"))) == len(modules)
    assert not list(packages.rglob("*.lmno"))
    run("--compile-internals", packages)
    for name in modules:
        assert pkg(name).read_bytes() == before[name]
        assert "LMC verified" in run("--verify", pkg(name))[0]
        assert "LMC format: 2" in run("--info", pkg(name))[0]

    code = """addm //Console, math, random, time, filemgr, OS, systcm, smanip, rescon, multitasks, codeExtension, pkgExtension//
#[Console, math, random, time, filemgr, OS, systcm, smanip, rescon, multitasks, codeExtension, pkgExtension]#.init()
assert(math.sqrt(81)==9)
assert(random.randint(4,4)==4)
assert(time.end(time.start())>=0)
assert(codeExtension.argc()==0)
assert(pkgExtension.argc()==0)
codeExtension.defin("answer",(),return:(int)):{return 42}
assert(codeExtension.method("answer",())==42)
assert(rescon.lvm_enabled())
Console.println("internal packages OK")
"""
    for mode in ("0", "1"):
        assert script("all", code, vm=mode)[0].strip() == "internal packages OK"
    script("lazy", "assert(from #math# use {sqrt(81)}==9)\nfrom //math// load {sqrt}\nassert(sqrt(49)==7)\n")
    script("legacy", 'addm //lumlan, math//\n#[lumlan, math]#.init()\nassert(math.sqrt(81)==9)\nlumlan.cprint("OK")\n', legacy=True)
    # Ordinary user LMC must still enforce its syntax-mode header.
    run("--verify", pkg("math"), legacy=True, fail=True)

    source = root / "answer.lmno"
    source.write_text("function answer(;return:(int)):{return 42}\n", encoding="utf-8")
    run("--compile", source)
    source.unlink()
    script("sourcefree", "addm //answer//\nanswer.init()\nassert(answer.answer()==42)\n")
    script("sourcefree_lazy", "assert(from #answer# use {answer()}==42)\n")
    import_math = "addm //math//\nmath.init()\n"
    pkg("math").unlink()
    assert "missing internal LMC" in "".join(script("missing", import_math, fail=True))
    pkg("math").write_bytes(b"bad")
    script("corrupt", import_math, fail=True)
    pkg("math").write_bytes(before["random"])
    assert "internal LMC exports" in "".join(script("wrong", import_math, fail=True))
    pkg("math").write_bytes(before["math"])
    script("reserved", "from //_native_math// load {sqrt}\n", fail=True)
    script("restored", import_math)
print("Internal LMC packages: PASS (12 packages, Generic/Optimized, legacy, source-free import, corruption)")
