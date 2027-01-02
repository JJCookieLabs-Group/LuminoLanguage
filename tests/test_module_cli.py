"""Integration test: launch a package with exact argv and use its return as status."""
import hashlib
import os
import shutil
import pathlib
import subprocess
import sys
import tempfile

exe = pathlib.Path(sys.argv[1]).resolve()

with tempfile.TemporaryDirectory() as tmp:
    root = pathlib.Path(tmp)
    home = root / "home"
    env = dict(os.environ, LUMINO_HOME=str(home), LUMINO_LEGACY="0")
    count = 0

    def write(path, source):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(source, encoding="utf-8")

    def run(*args, expected=0, contains=None, output=None):
        global count
        count += 1
        proc = subprocess.run([str(exe), *args], cwd=root, env=env,
                              capture_output=True, encoding="utf-8", timeout=10)
        assert proc.returncode == expected, (args, proc)
        if contains:
            assert contains in proc.stderr, (args, proc)
        if output is not None:
            assert proc.stdout == output, (args, proc)
        return proc

    # Installed pure-Lumino package (not adjacent to the executable or cwd).
    pkg = home / "packages" / "ext" / "test_modulecli" / "test_modulecli.lmno"
    write(pkg, '''addm //pkgExtension, Console//
#[pkgExtension, Console]#.init()
pkgExtension.defin("main",(args:(lst)),return:(int)):{
    for (arg:(string) in args):{Console.println("["+arg+"]")}
    return args.len()
}
''')
    for mode in ("0", "1"):
        env["LUMINO_VM"] = mode
        for flag in ("--mdl", "--module", "-mdl"):
            payload = ["--gui", "--check", "-x", "", "two words", "a\\b", '"quotes"',
                       "é 中文 😄", ");{return 42}", "--", "--version"]
            run(flag, "test_modulecli", *payload, expected=len(payload),
                output="".join("["+value+"]\n" for value in payload))
        run("--mdl", "test_modulecli", output="")
        run("--mdl", "test_modulecli", "create", "my archive.jjc1",
            expected=2, output="[create]\n[my archive.jjc1]\n")

    if len(sys.argv) > 2:
        plugin = pathlib.Path(sys.argv[2]).resolve()
        target = home / "packages" / "ext" / "nativecli" / plugin.name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(plugin, target)
        (target.parent / "native.sha256").write_bytes((hashlib.sha256(target.read_bytes()).hexdigest()+"\n").encode("ascii"))
        payload = ["--gui", "", "two words", "a\\b", '"quotes"', "é 中文 😄", "--check"]
        run("--mdl", "nativecli", *payload, expected=len(payload),
            output="".join("["+value+"]\n" for value in payload))
        run("--mdl", "nativecli", output="")
        write(root / "native_scalar_aliases.lmno", '''addm //Console//
Console.init()
list floats:(float)=[]
list bools:(bool)=[]
for(var i:(int)=0,i<12000,i++):{floats.append(i*0.25) bools.append(i%2==0)}
var first:(float)=floats[0]
var second:(float)=floats[1]
var firstFlag:(bool)=bools[0]
var secondFlag:(bool)=bools[1]
assert(floats[0]==first AND floats[1]==second AND bools[0]==firstFlag)
addm //nativecli//
nativecli.init()
assert(nativecli.touch_scalars(floats,bools)==24000)
assert(first==9.5 AND firstFlag==FALSE)
assert(second==0.25 AND secondFlag==FALSE)
Console.println(42)
''')
        for vm,local in (("1","1"),("0","1"),("1","0")):
            env.update(LUMINO_VM=vm,LUMINO_LVM_LOCAL=local)
            run("native_scalar_aliases.lmno",output="42\n")


    # Source module in current directory, with distinct plain function "main":
    write(root / "localcli.lmno", '''addm //pkgExtension//
pkgExtension.init()
function main(args:(lst);return:(int)):{return 97}
pkgExtension.defin("main",(args:(lst)),return:(int)):{return 255}
''')
    run("--mdl", "localcli", expected=255)

    write(root / "voidcli.lmno", '''addm //pkgExtension//
pkgExtension.init()
pkgExtension.defin("main",(args:(lst)),return:(VOID)):{pass}
''')
    run("--mdl", "voidcli")
    write(root / "plaincli.lmno", 'function main(args:(lst);return:(int)):{return 0}\n')
    run("--mdl", "plaincli", expected=1, contains="no public pkgExtension main")
    write(root / "privatecli.lmno", '''addm //pkgExtension//
pkgExtension.init()
pkgExtension.defin("_main",(args:(lst)),return:(int)):{return 0}
''')
    run("--mdl", "privatecli", expected=1, contains="no public pkgExtension main")

    for expr, ret, message in [
        ("-1", "int", "exit status out of range"),
        ("256", "int", "exit status out of range"),
        ("99999999999999999999999999999999", "int", "exit status out of range"),
        ('"bad"', "string", "must return VOID or an integer"),
        ("TRUE", "bool", "must return VOID or an integer"),
    ]:
        write(root / "badreturn.lmno", f'''addm //pkgExtension//
pkgExtension.init()
pkgExtension.defin("main",(args:(lst)),return:({ret})):{{return {expr}}}
''')
        run("--mdl", "badreturn", expected=1, contains=message)

    run("--mdl", expected=1, contains="requires MODULE")
    for invalid in ("", "foo/bar", "..", "a.b", "bad name", "../plaincli", "-a", "é", "a"*65):
        run("--mdl", invalid, expected=1, contains="invalid module identifier")
    run("--mdl", "nonexistent_modulecli", expected=1,
        contains="module not found: nonexistent_modulecli")
    assert "--mdl MODULE [ARGS...]" in run("--help").stdout

    write(root / "normal.lmno", 'from #Console# use {println("Normal")}\n')
    run("normal.lmno", output="Normal\n")
    run("run", "normal.lmno", output="Normal\n")
    run("check", "normal.lmno", output="Syntax OK\n")

print(f"MODULE_CLI_OK {count} invocations; argv, package lookup, exit status, validation, file mode")
