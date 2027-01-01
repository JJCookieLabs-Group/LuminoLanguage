"""Detailed bytecode inspection, while retaining historical disassembly output."""
import os
import pathlib
import re
import subprocess
import sys
import tempfile

exe = pathlib.Path(sys.argv[1]).resolve()

def run(*args, fail=False):
    result = subprocess.run([str(exe), *map(str, args)], capture_output=True,
                            encoding='utf-8', timeout=20,
                            env=dict(os.environ, LUMINO_LEGACY='0'))
    assert (result.returncode != 0) == fail, (args, result.stderr, result.stdout)
    return result.stdout

def inspect(path):
    out = run('--inspect', path)
    rows = re.findall(r'^\s+@\d+ line=(?:\d+|-) ([A-Z_]+)(?: |$)', out, re.M)
    blocks = re.findall(r'^\s*block \d+ ', out, re.M)
    summary = re.search(r'Summary: (\d+) instructions, (\d+) blocks,', out)
    assert rows and int(summary[1]) == len(rows) and int(summary[2]) == len(blocks), out
    counts = dict((opcode, int(n)) for opcode, n in re.findall(r'^  ([A-Z_]+): (\d+)$', out, re.M))
    assert counts and sum(counts.values()) == len(rows), out
    assert all(rows.count(opcode) == count for opcode, count in counts.items()), out
    return out, out[out.index('Canonical LumVM bytecode'):]

with tempfile.TemporaryDirectory() as td:
    path = pathlib.Path(td)
    source = path / 'inspect.lmno'
    source.write_text('''addm //Console// as .
.init()
function square(x:(int);return:(int)):{
    return x*x
}
list xs:(int)=[1,2,3]
if (xs.len()>0 AND square(3)==9):{
    .println("a\\nb")
}
''', encoding='utf-8')
    full, listing = inspect(source)
    for expected in ('function "square"', 'parameter "x" types=["int"]',
                     'LIST count=3', 'JUMP_FALSE target=@', 'line=3 DEFINE',
                     'constant(string)="a\\nb"', 'member="println"', 'argc=1'):
        assert expected in full, (expected, full)
    for version in (1, 2):
        binary = path / f'out{version}.lmc'
        run('--compile', source, '-o', binary, '--format', version)
        compiled_full, compiled_listing = inspect(binary)
        assert f'LMC format: {version}' in compiled_full
        assert compiled_listing == listing, (compiled_listing, listing)
        assert 'IMPORT_DEFAULT' in run('--disassemble', binary)
        assert run(binary) == 'a\nb\n'
    assert 'IMPORT_DEFAULT' in run('--lvm-disassemble', source)
    asm = path / 'asm.lasm'
    asm.write_text('CONST 18446744073709551616\nCALL println 1\nHALT\n')
    asm_full, asm_listing = inspect(asm)
    assert 'constant(int)="18446744073709551616"' in asm_full
    assert 'instruction ordinals' in asm_full
    run('--compile', asm)
    assert inspect(asm.with_suffix('.lmc'))[1] == asm_listing
    broken = path / 'broken.lmc'
    broken.write_bytes(asm.with_suffix('.lmc').read_bytes()[:-1])
    run('--inspect', broken, fail=True)
    run('--inspect', path/'missing.lmno', fail=True)
    run('--inspect', path/'unknown.txt', fail=True)
    run('--inspect', fail=True)
    run('--inspect', source, 'extra', fail=True)
    assert '--inspect FILE.lmno|FILE.lasm|FILE.lmc' in run('--help')
print('Bytecode inspection: source, LMC1, LMC2, LASM and invalid input passed')
