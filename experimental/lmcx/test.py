"""Run with python test.py /path/to/lmcx (development only)."""
import pathlib
import tempfile
import subprocess
import sys
import struct
exe = str(pathlib.Path(sys.argv[1]).resolve())
base = pathlib.Path(__file__).parent
checks = 0

def run(args, expected, code=0):
    global checks
    p = subprocess.run([exe, *map(str,args)], text=True, capture_output=True, timeout=5)
    assert p.returncode == code, (args, p.returncode, p.stdout, p.stderr)
    assert expected in p.stdout+p.stderr, (args, p.stdout, p.stderr)
    checks += 1
    return p

with tempfile.TemporaryDirectory() as td:
    d = pathlib.Path(td)
    for name,output in {
        "hello":"Hello, World!\n","countdown":"3\n2\n1\n",
        "collections":"20\n[42, 20, 30]\n12\n",
        "functions":"42\n","types":"3\nFALSE\nHello, World\n"
    }.items():
        src=base/"examples"/(name+".lma")
        dest=d/(name+".lmcx")
        assert run([src],output).stdout == output
        run(["--compile",src,dest],"bytes written")
        assert run([dest],output).stdout == output
        run(["--disassemble",dest],"0: CONST")
        assert dest.read_bytes()[:5]==b"LMCX\x01"
    errors = [
        ("POP\n","Stack underflow"),
        ("CONST 9223372036854775807\nCONST 1\nBINARY +\n","Integer overflow"),
        ("CONST -9223372036854775808\nCONST -1\nBINARY *\n","Integer overflow"),
        ("CONST 1\nCONST 0\nBINARY /\n","Division by zero"),
        ("JUMP 99\n","Invalid address"),
        ("CLOSURE\n","Wrong number of operands"),
        ("CONST 3\nCALL_NAMED f 1\nHALT\nf:\nPOP\n","Stack underflow"),
        ("LOAD abc\n","Undefined variable"),
        ("CONST 1\nCONST 2\nLIST 2\nCONST 3\nGET_INDEX\n","Index out of range"),
    ]
    for n,(src,msg) in enumerate(errors):
        f=d/f"bad{n}.lma";f.write_text(src);run([f],msg,1)
    for n,(raw,msg) in enumerate([
        (b"LMCX\1"+struct.pack("<I",1)+b"\x00","Truncated bytecode"),
        (b"LMCX\1"+struct.pack("<I",1)+b"\xff","Unknown opcode"),
        (b"LMCX\1"+struct.pack("<I",1)+b"\x12","Truncated bytecode"),
        (b"LMCX\1"+struct.pack("<I",1)+b"\x05"+struct.pack("<I",1),"Invalid jump target"),
        (b"LMCX\1"+struct.pack("<I",1)+b"\x29\0","Trailing bytes"),
        (b"LMC\0LVM\n","bad header"),
    ]):
        f=d/f"raw{n}.lmcx";f.write_bytes(raw);run([f],msg,1)
    extra = {
      "settuple": ('CONST 1\nCONST 1\nCONST 2\nSET 3\nCALL len 1\nCALL println 1\nCONST 10\nCONST 20\nTUPLE 2\nCONST 0\nGET_INDEX\nCALL println 1\nHALT\n',"2\n10\n"),
      "more": ('NOP\nCONST 5\nDECLARE x\nPOP\nLOAD x\nTRUTH\nSPECIAL assert\nCONST "abcd"\nCONST 1\nCONST 3\nSLICE\nCALL println 1\nCONST "k"\nCONST 1\nDICT 1\nCONST 42\nSET_ATTR k\nGET_ATTR k\nCALL println 1\nHALT\n',"bc\n42\n"),
      "call": ('CALL_NAMED start 0\nCALL println 1\nHALT\nstart:\nCONST 9\nARG_PACK 1\nCALL len 1\nSIGNAL return\n',"1\n"),
      "branch": ('CONST FALSE\nJUMP_FALSE end\nCONST "BAD"\nCALL println 1\nend:\nPOP\nCONST 1\nCALL println 1\nHALT\n',"1\n"),
      "jump": ('JUMP end\nCONST "BAD"\nCALL println 1\nend:\nCONST 2\nCALL println 1\nHALT\n',"2\n"),
    }
    for n,(src,msg) in extra.items():
        f=d/(n+".lma");f.write_text(src);run([f],msg)
print(f"{checks} checks passed")
