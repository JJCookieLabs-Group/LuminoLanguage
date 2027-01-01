"""CLI LASM execution: native canonical LMC2 and explicitly limited LMCX fallback."""
import os, subprocess, sys, tempfile, pathlib, struct, zlib, random
if hasattr(sys, "set_int_max_str_digits"): sys.set_int_max_str_digits(0)
exe=pathlib.Path(sys.argv[1]).resolve()
checks=0
def run(args, expected=None, error=None, mode=('1','1')):
    global checks
    q=subprocess.run([str(exe),*map(str,args)],env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM=mode[0],LUMINO_LVM_LOCAL=mode[1]),capture_output=True,encoding='utf-8',timeout=30)
    if error:
        assert q.returncode!=0 and error in q.stderr+q.stdout,(args,q.returncode,q.stdout,q.stderr)
    else:
        assert q.returncode==0,(args,q.returncode,q.stdout,q.stderr)
        if expected is not None:assert q.stdout==expected,(args,q.stdout,expected)
    checks+=1
    return q
with tempfile.TemporaryDirectory() as td:
    p=pathlib.Path(td)
    hello=p/'hello.lasm'
    hello.write_text('CONST "Hello, World!"\nCALL println 1\nHALT\n')
    native=p/'native.lasm'
    native.write_text('''IMPORT_DEFAULT Console
CALL Console.init 0
IMPORT_DEFAULT systcm
CALL systcm.init 0
CONST 255
DECLARE n uint8
CALL println 1
LOAD int32
CONST 2
CALL alloc 2
DECLARE p ptr(int32)
POP
LOAD p
CONST 0
CONST 42
SET_INDEX
POP
LOAD p
CONST 0
GET_INDEX
CALL println 1
LOAD int32
CALL sizeof 1
CALL println 1
LOAD p
CALL free 1
POP
HALT
''')
    dot=p/'dot.lasm'
    dot.write_text('IMPORT_DEFAULT Console .\nIMPORT_DEFAULT math .\nCALL .init 0\nCONST 81\nCALL .sqrt 1\nCALL .println 1\nHALT\n')
    for src,expected in [(hello,'Hello, World!\n'),(native,'255\n42\n4\n'),(dot,'9.0\n')]:
        run(['check',src], 'LASM verified\n')
        run(['--compile',src])
        compiled=src.with_suffix('.lmc')
        data=compiled.read_bytes()
        assert data[:8]==b'LMC\0LVM\n'
        assert struct.unpack('<4I',data[8:24])==(2,0,len(data)-24,zlib.crc32(data[24:]))
        run(['--verify',compiled])
        for mode in [('0','0'),('1','0'),('1','1')]:
            run([src],expected,mode=mode)
            run(['run',src],expected,mode=mode)
            run([compiled],expected,mode=mode)
    # Signed literals beyond int64, exact boundary values, and arithmetic whose result
    # crosses 64 bits; compare actual native LVM output against Python's integer oracle.
    rng=random.Random(265015)
    ints=[0,1,-1,2**63-1,-2**63,2**63,-2**63-1,2**64-1,2**64,-2**64,2**1024,-(2**1024)]
    pairs=[(rng.getrandbits(rng.choice((64,65,128,512,1024)))*rng.choice((-1,1)),
            rng.getrandbits(rng.choice((64,65,128,512,1024)))*rng.choice((-1,1))) for _ in range(150)]
    lines=['IMPORT_DEFAULT Console .','CALL .init 0']
    wanted=[]
    for number in ints:
        lines.extend([f'CONST {number}','CALL .println 1']);wanted.append(str(number))
    for raw,number in [('+0009223372036854775808',2**63),('-0009223372036854775809',-2**63-1),('-000',0),('+000',0)]:
        lines.extend(['CONST '+raw,'CALL .println 1']);wanted.append(str(number))
    for a,b in pairs:
        lines.extend([f'CONST {a}',f'CONST {b}','BINARY +','CALL .println 1']);wanted.append(str(a+b))
    lines.append('HALT')
    bigint=p/'bigint.lasm'
    bigint.write_text('\n'.join(lines)+'\n')
    expected='\n'.join(wanted)+'\n'
    run(['check',bigint],'LASM verified\n')
    run(['--compile',bigint])
    run(['--verify',bigint.with_suffix('.lmc')])
    for mode in [('0','0'),('1','0'),('1','1')]:
        run([bigint],expected,mode=mode)
        run([bigint.with_suffix('.lmc')],expected,mode=mode)
    # The full documented native LMC2 magnitude bound is accepted, but a value one bit
    # outside it is rejected before emitting bytecode. No silent truncation.
    greatest=(1<<(32768*8))-1
    bound=p/'bound.lasm'
    bound.write_text(f'CONST {greatest}\nCALL println 1\nCONST {-greatest}\nCALL println 1\nHALT\n')
    run(['--compile',bound])
    run(['--verify',bound.with_suffix('.lmc')])
    for mode in [('0','0'),('1','0'),('1','1')]:
        run([bound],f'{greatest}\n{-greatest}\n',mode=mode)
        run([bound.with_suffix('.lmc')],f'{greatest}\n{-greatest}\n',mode=mode)
    too_wide=p/'too-wide.lasm'
    for number in [1<<(32768*8),-(1<<(32768*8))]:
        too_wide.write_text(f'CONST {number}\nCALL println 1\nHALT\n')
        run([too_wide],error='LASM integer literal exceeds LMC2 BigInt limit')
        run(['--compile',too_wide],error='LASM integer literal exceeds LMC2 BigInt limit')
    # The old LMCX stack engine does not accept a BigInt mixed with legacy-only operations.
    mixed=p/'legacy-bigint.lasm'
    mixed.write_text('CONST 18446744073709551616\nPOP\nloop:\nCONST FALSE\nJUMP_TRUE loop\nPOP\nHALT\n')
    run([mixed],error='LASM BigInt requires canonical LMC2')
    loop=p/'loop.lasm'
    loop.write_text('CONST 3\nSTORE I\nPOP\nloop:\n LOAD I\n CALL println 1\n CONST 1\n COMPOUND_NAME I -\n LOAD I\n JUMP_TRUE loop\n POP\n HALT\n')
    run([loop],'3\n2\n1\n')
    run(['check',loop],'LASM parsed\n')
    run(['--compile',loop],error='assembler cannot lower')
    run([loop,'--profile'],error='legacy LASM does not support')
    module=p/'mod.lasm';module.write_text('DEFINE twice fn 1\nHALT\nfn:\n LOAD_LOCAL 0\n CONST 2\n BINARY *\n SIGNAL return\n')
    importer=p/'use.lasm';importer.write_text('IMPORT "mod.lasm"\nCONST 21\nCALL mod.twice 1\nCALL println 1\nHALT\n')
    run([importer],'42\n')
    bad=p/'bad.lasm'
    for source,error in [('BOGUS\nHALT\n','Unknown instruction'),('CONST 1\nDECLARE x int7\nHALT\n','Unsupported fixed annotation'),('IMPORT_DEFAULT math.wrong\nHALT\n','invalid IMPORT_DEFAULT module')]:
        bad.write_text(source)
        run([bad],error=error)
        run(['--compile',bad],error=error)
    bad.write_text('CONST "once"\nCALL println 1\nCONST 1\nCONST 0\nBINARY /\nPOP\nHALT\n')
    q=run([bad],error='division')
    assert q.stdout=='once\n',q.stdout
    run([hello,'--disk-cache'],error='adaptive run requires')
    run(['--compile',hello,'--format','1'],error='LASM requires LMC2')
    assert not list(p.glob('*.lmcx'))
print(f'{checks} LASM CLI checks passed')
