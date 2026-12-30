"""Optional second argument: official Lumino 2.6.3-dev2 executable."""
import pathlib, subprocess, sys, tempfile, struct, zlib, os
base=pathlib.Path(__file__).parent
exe=pathlib.Path(sys.argv[1]).resolve()
ref=pathlib.Path(sys.argv[2]).resolve() if len(sys.argv)>2 else None
env=dict(os.environ,LUMINO_LEGACY="0",LUMINO_VM="0")
checks=0
def run(exe,args,out=None,err=None):
    global checks
    p=subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,timeout=10,env=env)
    if err:
        assert p.returncode!=0 and err in p.stderr+p.stdout,(p.returncode,p.stdout,p.stderr)
    else:
        assert p.returncode==0,(args,p.returncode,p.stdout,p.stderr)
        if out is not None:assert p.stdout==out,(args,p.stdout,out)
    checks+=1
    return p
with tempfile.TemporaryDirectory() as d:
    d=pathlib.Path(d)
    for n,out in [('hello','Hello World!\n43\n'),('loop','3\n2\n1\n')]:
        f=base/'fixtures'/f'{n}.lmc'
        run(exe,[f],out)
        run(exe,['--verify',f])
        run(exe,['--disassemble',f])
        if ref:
            src=base/'fixtures'/f'{n}.lmno'
            alt=d/f'{n}-ref.lmc'
            run(ref,['--compile',src,'-o',alt])
            run(exe,[alt],out)
    for n,out in [('hello','Hello, World!\n'),('types','3.0\nFALSE\nHello, World\n'),('math','5.0\n')]:
        f=base/'examples'/f'{n}.lma'
        dest=d/f'{n}.lmc'
        run(exe,['--compile',f,dest])
        data=dest.read_bytes()
        assert data[:8]==b'LMC\0LVM\n'
        ver,syntax,length,crc=struct.unpack('<4I',data[8:24])
        assert (ver,syntax,length,crc)==(2,0,len(data)-24,zlib.crc32(data[24:]))
        run(exe,[dest],out)
        run(exe,['--run-lmc',f],out)
        run(exe,['--verify',dest])
        if ref:
            run(ref,['--verify',dest])
            run(ref,[dest],out)
        bad=d/'corrupt.lmc';bad.write_bytes(data[:-1]+bytes([data[-1]^1]))
        run(exe,[bad],err='length/CRC mismatch')
    run(exe,['--compile',base/'examples/countdown.lma',d/'backward.lmc'],err='backward jumps')
    run(exe,['--compile-x',base/'examples/countdown.lma',d/'backward.lmcx'])
    run(exe,[d/'backward.lmcx'],'3\n2\n1\n')
print(f'{checks} LMC2 checks passed')
