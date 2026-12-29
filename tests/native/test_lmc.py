"""LMC1/LMC2 roundtrips and CLI context contracts (no third-party Python modules)."""
import os
import pathlib
import struct
import subprocess
import sys
import tempfile
import zlib

engine = pathlib.Path(sys.argv[1]).resolve()

def run(*a, fail=False, legacy=False):
    env = dict(os.environ, LUMINO_LEGACY="1" if legacy else "0")
    result = subprocess.run([str(engine), *map(str,a)], capture_output=True,
                            text=True, encoding="utf-8", errors="replace", timeout=30, env=env)
    if bool(result.returncode) != fail:
        raise AssertionError((a, result.returncode, result.stdout, result.stderr))
    return result.stdout.strip()

with tempfile.TemporaryDirectory() as tmp:
    root = pathlib.Path(tmp)
    src = root / "test.lmno"
    lmc = root / "test.lmc"
    src.write_text(r"""addm //Console, codeExtension, pkgExtension//
#[Console, codeExtension, pkgExtension]#.init()
function sum(n:(int);return:(int)):{
    var x:(int)=0
    for (var i:(int)=0,i<n,i++):{
        if (i%2==0):{continue}
        x+=i
    }
    return x
}
var big:(int)=123456789012345678901234567890
var f:(float)=1.25
list a:(int)=[1,2,3]
var n:(int)=0
for (v:(int) in a):{n+=v}
while (n<10):{n++}
assert(sum(10)==25)
assert(n==10)
assert(big+1==123456789012345678901234567891)
assert(f==1.25)
assert(codeExtension.argc()==4)
assert(codeExtension.arg(0)=="--check")
assert(codeExtension.hasArg("--check"))
assert(codeExtension.arg(1)=="中文")
assert(codeExtension.arg(2)=="")
assert(codeExtension.arg(3)=="a b")
list args:(any)=codeExtension.args()
args.append("NEW")
assert(codeExtension.argc()==4)
assert(pkgExtension.arg(1)=="中文")
Console.println("OK",sum(10),n,big,f)
Console.println(codeExtension.mode())
""", encoding="utf-8")
    args = ("--check", "中文", "", "a b")
    source_out = run(src,*args)
    assert source_out.endswith("source"), source_out
    run("--compile",src)
    assert lmc.read_bytes().startswith(b"LMC\0LVM\n")
    assert run("--verify",lmc)=="LMC verified"
    assert "LMC format: 2" in run("--info",lmc)
    assert "IMPORT" in run("--disassemble",lmc)
    # Identical bytes across independent compilation.
    other=root/"other.lmc"
    run("--compile",src,"-o",other)
    assert other.read_bytes()==lmc.read_bytes()
    run("--compile",src,fail=True)
    old=root/"legacy_format.lmc"
    run("--compile",src,"--format","1","-o",old)
    assert "LMC format: 1" in run("--info",old)
    assert lmc.stat().st_size < old.stat().st_size
    src.unlink()
    assert run(lmc,*args)==source_out.removesuffix("source")+"bytecode"
    assert run(old,*args)==source_out.removesuffix("source")+"bytecode"
    good=lmc.read_bytes()
    for i, bad in enumerate((b"", good[:-1], b"BAD!"+good[4:],
                             good[:8]+struct.pack("<I",99)+good[12:],
                             good[:-1]+bytes([good[-1]^1]),
                             good+b"x")):
        path=root/f"bad{i}.lmc";path.write_bytes(bad)
        run("--verify",path,fail=True);run(path,fail=True)
    # A hostile payload with a recomputed checksum still fails structural verification.
    # Minimal compact payload: 0 strings, 0 constants, one opcode (count+1=2).
    payload=bytes([0,0,2,255,0])
    bad=root/"badopcode.lmc"
    bad.write_bytes(good[:16]+struct.pack("<I",len(payload))+struct.pack("<I",zlib.crc32(payload))+payload)
    run("--verify",bad,fail=True);run(bad,fail=True)
    run(lmc,*args,legacy=True,fail=True)
    # Source-free module with explicit initialization and new extension spelling.
    mod=root/"mylib.lmno"
    mod.write_text('''addm //codeExtension//
codeExtension.init()
codeExtension.defin("answer",(),return:(int)):{return 42}
function plus(x:(int);return:(int)):{return x+1}
''',encoding="utf-8")
    run("--compile",mod);mod.unlink()
    client=root/"client.lmno"
    client.write_text('''addm //mylib, Console//
#[mylib, Console]#.init()
assert(mylib.codeExtension.method("answer",())==42)
from //mylib// load {plus}
assert(plus(41)==42)
Console.println("module OK")
''',encoding="utf-8")
    assert run(client)=="module OK"
    # Lazy access should behave like the source module without executing other members.
    lazy=root/"lazy.lmno"
    lazy.write_text("from #mylib# use {plus(41)}\n",encoding="utf-8")
    lazy.write_text("assert(from #mylib# use {plus(41)}==42)\n",encoding="utf-8")
    run(lazy)
    (root/"lazybad.lmno").write_text('var a:(int)=42\nvar bad:(int)=1/0\n',encoding="utf-8")
    run("--compile",root/"lazybad.lmno");(root/"lazybad.lmno").unlink()
    lazy.write_text("assert(from #lazybad# use {a}==42)\n",encoding="utf-8")
    run(lazy)
    perf=root/"optimized.lmno"
    perf.write_text("""addm //Console, rescon//
#[Console, rescon]#.init()
function step(x:(int),i:(int);return:(int)):{return (x*17+i)%1000003}
var x:(int)=1
for (var i:(int)=0,i<10000,i++):{x=step(x,i)}
list a:(int)=[]
for (var i:(int)=0,i<10000,i++):{a.append(i)}
var total:(int)=0
for (v:(int) in a):{total+=v}
assert(total==49995000)
Console.println(x)
Console.println(rescon.vm_loops())
Console.println(rescon.lvm_generic_loops())
""",encoding="utf-8")
    expected=run(perf)
    assert int(expected.splitlines()[-2])>=2,expected
    run("--compile",perf)
    assert run(perf.with_suffix(".lmc"))==expected
print("LMC/codeExtension contracts: PASS")
