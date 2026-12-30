import pathlib, subprocess, sys, tempfile
exe=pathlib.Path(sys.argv[1]).resolve()
checks=0
def run(args, expected='', err=None, data=''):
    global checks
    p=subprocess.run([str(exe),*map(str,args)],input=data,text=True,capture_output=True,timeout=5)
    assert (p.returncode!=0 and err in p.stderr) if err else (p.returncode==0 and expected in p.stdout), (p.returncode,p.stdout,p.stderr)
    checks+=1
    return p
with tempfile.TemporaryDirectory() as tmp:
    d=pathlib.Path(tmp)
    f=d/'loop.lma'
    f.write_text('IMPORT "math"\nCONST 3\nSTORE I\nPOP\nloop:\nLOAD I\nCALL println 1\nLOAD I\nCONST 1\nBINARY -\nSTORE I\nJUMP_TRUE again\nPOP\nHALT\nagain:\nPOP\nJUMP loop\n')
    assert run([f],'3\n2\n1\n').stdout=='3\n2\n1\n'
    run(['--compile-x',f,d/'loop.lmcx'],'bytes written')
    assert run([d/'loop.lmcx'],'3\n2\n1\n').stdout=='3\n2\n1\n'
    run(['--compile',f,d/'loop.lmc'],err='backward jumps')
    f=d/'guess.lma'
    f.write_text((pathlib.Path(__file__).parent/'examples/guess.lma').read_text().replace('CONST 1\nCONST 10','CONST 5\nCONST 5'))
    run([f],'Bravo !',data='3\n5\n')
    run(['--compile-x',f,d/'guess.lmcx'],'bytes written')
    run([d/'guess.lmcx'],'Bravo !',data='3\n5\n')
    run([f],err='End of input',data='')
    f=d/'math.lma';f.write_text('IMPORT "math"\nCONST 25\nCALL math.sqrt 1\nCALL println 1\nHALT\n')
    run([f],'5\n')
    f=d/'bad.lma';f.write_text('CONST 1\nCONST 2\nCALL random.randint 2\nHALT\n')
    run([f],err='Module not imported')
    f.write_text('IMPORT random\nCONST 3\nCONST 1\nCALL random.randint 2\nHALT\n')
    run([f],err='Invalid randint bounds')
print(f'{checks} import/loop checks passed')
