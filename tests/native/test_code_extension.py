"""Cross-platform contract tests for codeExtension and its compatibility alias."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

engine = Path(sys.argv[1]).resolve()
env = dict(os.environ, LUMINO_LEGACY="0")
passed = []
failed = []
imports = "addm //Console, codeExtension, pkgExtension//\n#[Console, codeExtension, pkgExtension]#.init()\n"


def case(name, test):
    try:
        test()
        passed.append(name)
        print("PASS", name, flush=True)
    except Exception as exc:
        failed.append(name)
        print("FAIL", name, repr(exc), flush=True)


with tempfile.TemporaryDirectory(prefix="lumino-ce-") as tmp:
    root = Path(tmp) / "space 中文"
    root.mkdir()

    def run(*args, status=0, stdin=None):
        p = subprocess.run([str(engine), *map(str, args)], cwd=root, env=env,
                           encoding="utf-8", errors="replace", input=stdin,
                           capture_output=True, timeout=30)
        assert p.returncode == status, (args, p.returncode, p.stdout, p.stderr)
        if status == 0:
            assert "LuminoError:" not in p.stderr, (args, p.stderr)
        return p

    def write(name, code):
        p = root / name
        p.write_text(code, encoding="utf-8")
        return p

    def script(name, code):
        return write(name + ".lmno", imports + code)

    def equivalent_path(got, expected):
        assert Path(got).resolve() == Path(expected).resolve(), (got, expected)

    arguments = ["--check", "中文é😀", "", "a b", 'quote"inside', "C:\\some path\\", "--check"]
    context = script("code test 中文", """
assert(codeExtension.argc()==7)
assert(codeExtension.hasArg("--check"))
assert(NOT codeExtension.hasArg("--CHECK"))
assert(codeExtension.hasArg(""))
assert(NOT codeExtension.hasArg("missing"))
list copy:(any)=codeExtension.args()
assert(copy.len()==7)
for (var i:(int)=0,i<7,i++):{
    assert(copy[i]==codeExtension.arg(i))
    assert(pkgExtension.arg(i)==copy[i])
    Console.println("ARG ",codeExtension.arg(i))
}
copy.append("modified")
assert(codeExtension.argc()==7)
assert(codeExtension.args().len()==7)
assert(NOT codeExtension.hasArg("modified"))
Console.println("ENTRY ",codeExtension.entry())
Console.println("EXE ",codeExtension.executable())
Console.println("CWD ",codeExtension.cwd())
Console.println("MODE ",codeExtension.mode())
Console.println("VERSION ",codeExtension.version())
if (codeExtension.isCompiled()):{Console.println("COMPILED yes")}
else():{Console.println("COMPILED no")}
""")
    def check_context(path, mode, cli=(), vm=None):
        old = env.get("LUMINO_VM")
        if vm is not None:
            env["LUMINO_VM"] = vm
        try:
            p = run(*cli, path, *arguments, stdin="continue\n" if mode == "debug" else None)
        finally:
            if old is None:
                env.pop("LUMINO_VM", None)
            else:
                env["LUMINO_VM"] = old
        lines = p.stdout.splitlines()
        assert [x[4:] for x in lines if x.startswith("ARG ")] == arguments, p.stdout
        fields = dict(x.split(" ", 1) for x in lines if x.startswith(("ENTRY ", "EXE ", "CWD ", "MODE ", "VERSION ", "COMPILED ")))
        equivalent_path(fields["ENTRY"], path)
        equivalent_path(fields["EXE"], engine)
        equivalent_path(fields["CWD"], root)
        assert fields["VERSION"] == "2.6.3-dev2", fields
        assert fields["MODE"] == mode, fields
        assert fields["COMPILED"] == ("yes" if mode == "bytecode" else "no"), fields

    case("source: all context methods + exact argv", lambda: check_context(context, "source"))
    case("source: run alias", lambda: check_context(context, "source", ("run",)))
    case("source: Generic VM", lambda: check_context(context, "source", vm="0"))
    case("debugger context", lambda: check_context(context, "debug", ("--debug",)))
    lmc2 = root / "context.lmc"
    lmc1 = root / "context1.lmc"
    def compiled():
        run("--compile", context, "-o", lmc2)
        run("--compile", context, "-o", lmc1, "--format", "1")
        context.unlink()
    case("compile both formats", compiled)
    case("LMC2: all context methods", lambda: check_context(lmc2, "bytecode"))
    case("LMC1: all context methods", lambda: check_context(lmc1, "bytecode"))
    case("LMC2: Generic VM", lambda: check_context(lmc2, "bytecode", vm="0"))

    zero = script("zero", """
assert(codeExtension.argc()==0)
assert(codeExtension.args().len()==0)
assert(NOT codeExtension.hasArg(""))
assert(codeExtension.mode()=="source")
assert(NOT codeExtension.isCompiled())
""")
    case("no arguments", lambda: run(zero))

    ext = script("extension", """
codeExtension.defin("sum",(x:(int),y:(int)),return:(int)):{return x+y}
pkgExtension.defin("answer",(),return:(int)):{return 42}
assert(codeExtension.method("sum",(2,3))==5)
assert(pkgExtension.method("sum",(4,3))==7)
assert(codeExtension.method("answer",())==42)
""")
    case("defin/method and legacy name interoperability", lambda: run(ext))
    aliased = write("alias.lmno", """
addm //codeExtension// as //ce//
ce.init()
assert(ce.argc()==1)
assert(ce.arg(0)=="yes")
""")
    case("import alias", lambda: run(aliased, "yes"))
    loaded = write("load.lmno", """
from //codeExtension// load {argc, arg}
assert(argc()==1)
assert(arg(0)=="yes")
""")
    case("from-load", lambda: run(loaded, "yes"))
    lazy = write("lazy.lmno", """
assert(from #codeExtension# use {argc()}==1)
assert(from #codeExtension# use {arg(0)}=="yes")
""")
    case("from-use", lambda: run(lazy, "yes"))

    for name, expr in [
        ("negative index", "arg(-1)"),
        ("index past end", "arg(1)"),
        ("huge index", "arg(123456789012345678901234567890)"),
        ("wrong index type", 'arg("x")'),
        ("wrong hasArg type", "hasArg(42)"),
        ("too few arguments", "arg()"),
        ("too many arguments", "argc(1)"),
        ("args arity", "args(1)"),
        ("cwd arity", "cwd(1)"),
        ("entry arity", "entry(1)"),
        ("executable arity", "executable(1)"),
        ("mode arity", "mode(1)"),
        ("version arity", "version(1)"),
        ("isCompiled arity", "isCompiled(1)"),
        ("hasArg arity", "hasArg()"),
        ("unknown extension method", 'method("not_defined",())'),
    ]:
        def invalid(expr=expr):
            p = script("invalid", "codeExtension." + expr + "\n")
            result = run(p, "only", status=1)
            assert "LuminoError:" in result.stderr, result.stderr
        case("reject " + name, invalid)

    module = script("contextmod", """
codeExtension.defin("main",(arguments:(lst)),return:(int)):{
    assert(arguments.len()==2)
    assert(arguments[0]=="--check")
    assert(arguments[1]=="中文")
    assert(codeExtension.argc()==2)
    assert(codeExtension.arg(0)==arguments[0])
    assert(codeExtension.arg(1)==arguments[1])
    assert(codeExtension.mode()=="module")
    assert(codeExtension.entry()=="contextmod")
    Console.println("MODULE PASS")
    return 7
}
codeExtension.defin("_secret",(),return:(int)):{return 42}
codeExtension.defin("caller",(),return:(string)):{return codeExtension.entry()}
""")
    def module_run():
        p = run("--mdl", "contextmod", "--check", "中文", status=7)
        assert "MODULE PASS" in p.stdout, (p.stdout, p.stderr)
    case("module CLI arguments and exit status", module_run)
    def compile_module():
        run("--compile", module)
        module.unlink()
    case("compile module without source", compile_module)
    case("LMC module CLI arguments and exit status", module_run)
    client = script("client", """
addm //contextmod//
contextmod.init()
Console.println(contextmod.codeExtension.method("caller",()))
""")
    case("external extension method sees process entry",
         lambda: equivalent_path(run(client).stdout.strip(), client))
    private = script("private", """
addm //contextmod//
contextmod.init()
contextmod.codeExtension.method("_secret",())
""")
    case("external private method rejected", lambda: run(private, status=1))

    def repl():
        p = run(stdin=imports + """
assert(codeExtension.mode()=="interactive")
assert(codeExtension.entry()=="")
assert(codeExtension.argc()==0)
assert(NOT codeExtension.isCompiled())
Console.println("REPL PASS")
quit()
""")
        assert "REPL PASS" in p.stdout, (p.stdout, p.stderr)
    case("interactive context", repl)

print(f"CODE_EXTENSION_COMPLETE {len(passed)}/{len(passed)+len(failed)}")
if failed:
    raise SystemExit("Failed: " + ", ".join(failed))
