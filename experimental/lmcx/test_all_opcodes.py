import pathlib, subprocess, sys, tempfile, shutil
base=pathlib.Path(__file__).parent
exe=pathlib.Path(sys.argv[1]).resolve()
checks=0
def run(args, expected=None, error=None):
    global checks
    p=subprocess.run([str(exe),*map(str,args)], text=True,capture_output=True,timeout=8)
    if error: assert p.returncode!=0 and error in p.stderr, (args,p.returncode,p.stdout,p.stderr)
    else:
        assert p.returncode==0,(args,p.returncode,p.stdout,p.stderr)
        if expected is not None:assert p.stdout==expected,(p.stdout,expected)
    checks+=1
    return p
with tempfile.TemporaryDirectory() as td:
    d=pathlib.Path(td)
    f=base/'examples/all_new.lma'
    output='7\n14\n2\n42\n10\n2\n1\n0\n1\n8\n9\ntwo\nboom\n<div>hello</div>\n4\n'
    run([f],output)
    run(['--compile-x',f,d/'all.lmcx'])
    run([d/'all.lmcx'],output)
    p=run(['--disassemble',d/'all.lmcx'])
    for n in ('SELECT','CLOSURE','MULTI','DEFINE','ENUM','IF_BLOCK','WHILE','FOR','EACH','SWITCH','TRY','WEB_BLOCK','COMPOUND_NAME','COMPOUND_ATTR_NAME','LOAD_MEMBERS'):
        assert ' '+n+' ' in p.stdout, n
    run(['--compile',f,d/'all.lmc'],error='assembler cannot lower')
    f=base/'examples/imports.lma'
    run([f],'42\n8\n7\n9\n')
    shutil.copytree(base/'examples/modules',d/'modules')
    shutil.copy(f,d/'imports.lma')
    run(['--compile-x',d/'imports.lma',d/'imports.lmcx'])
    run([d/'imports.lmcx'],'42\n8\n7\n9\n')
    run(['--compile-x',d/'modules/util.lma',d/'modules/util.lmcx'])
    (d/'modules/util.lma').unlink()
    f=d/'imports.lma';f.write_text(f.read_text().replace('modules/util.lma','modules/util.lmcx'))
    run([f],'42\n8\n7\n9\n')
    f=d/'cycle.lma';f.write_text('IMPORT "cycle.lma"\nHALT\n')
    run([f],error='Circular/deep module import')
    f=d/'bad.lma';f.write_text('IMPORT "missing.lma"\nHALT\n')
    run([f],error='Cannot open module')
    f.write_text('TRY handler end\nCALL_NAMED fn 0\nPOP\nJUMP end\nhandler:\nCALL println 1\nend:\nHALT\nfn:\nCONST "nested"\nSPECIAL raise\nSIGNAL return_void\n')
    run([f],'nested\n')
    f.write_text('IMPORT time\nCALL time.start 0\nCALL time.end 1\nCONST 0\nBINARY >=\nSPECIAL assert\nIMPORT math\nCONST 2\nCONST 3\nCALL math.pow 2\nCALL println 1\nIMPORT random\nCONST 1\nCALL random.seed 1\nCONST 7\nLIST 1\nCALL random.choice 1\nCALL println 1\nHALT\n')
    run([f],'8\n7\n')
print(f'{checks} all-opcode/module checks passed')
