"""Public dot namespace imports, explicit group initialization and portable LMC."""
import os, subprocess, sys, tempfile
from pathlib import Path
engine = Path(sys.argv[1]).resolve()
modes = [('0','0'),('1','0'),('1','1')]
n = 0
with tempfile.TemporaryDirectory(prefix='lumino-dot-import-') as td:
    root = Path(td)
    fixture = {
        'alpha': '''const answer:(int)=42
function twice(x:(int);return:(int)):{return 2*x}
function _private(;return:(int)):{return 9}
class Box:{
 var value:(int)=0
 function init(v:(int);return:(VOID)):{self.value=v}
}
''',
        'clash': 'const answer:(int)=3\n',
        'selective': '''addm //math,alpha// as .
.init()
function squareRoot(x:(int);return:(float)):{return .sqrt(x)+.answer}
''',
        'package_dot': '''addm //pkgExtension//
pkgExtension.init()
pkgExtension.defin("answerPkg",(x:(int)),return:(int)):{return x+1}
pkgExtension.defin("_secretPkg",(),return:(int)):{return 7}
''',
    }
    for name,src in fixture.items():
        (root/f'{name}.lmno').write_text(src,encoding='utf-8')
    main=root/'main.lmno'
    def execute(args,mode,stdin=None,fail=None):
        global n
        n+=1
        env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM=mode[0],LUMINO_LVM_LOCAL=mode[1],LUMINO_CACHE_DIR=str(root/'cache'))
        r=subprocess.run([str(engine),*map(str,args)],cwd=root,env=env,input=stdin,text=True,encoding='utf-8',errors='replace',capture_output=True,timeout=40)
        assert (r.returncode==0 if fail is None else r.returncode!=0 and fail in r.stderr),(args,mode,fail,r.stdout,r.stderr)
        return r.stdout.strip()
    def run(src,mode,flags=(),stdin=None,fail=None):
        main.write_text(src,encoding='utf-8')
        return execute([main,*flags],mode,stdin,fail)
    good='''addm //Console,math// as .
addm //time//
#[.,time]#.init()
var sqrt:(int)=7
assert(sqrt==7 AND .sqrt(81)==9)
assert(.pi==math.pi)
.println("DOT_OK")
addm //alpha// as .
.init()
assert(.answer==42 AND alpha.answer==42)
assert(.twice(9)==18)
dynamique b=.Box(5)
assert(b.value==5)
function inner(;return:(int)):{
    addm //alpha// as .
    .init()
    return .twice(3)
}
assert(inner()==6 AND .sqrt(25)==5)
addm //alpha// as .
.init()
assert(.answer==42)
'''
    for mode in modes:
        for flags in [(),('--progressive-run',),('--disk-cache',),('--low-memory',),('--disk-cache','--low-memory'),('--progressive-run','--low-memory')]:
            assert run(good,mode,flags)=='DOT_OK'
        assert run('^'+'x'*70000+'^\n'+good,mode)=='DOT_OK'
        for fmt in ('1','2'):
            target=root/f'dot-{mode[0]}-{mode[1]}-{fmt}.lmc'
            main.write_text(good,encoding='utf-8')
            execute(['--compile',main,'-o',target,'--format',fmt],mode)
            assert execute([target],mode)=='DOT_OK'
        assert run('addm //Console// as .\n.init()\nvar x:(int)=0\n.scan(x)\n.println(x)',mode,stdin='25\n')=='25'
        assert run('addm //math// as #default#\nmath.init()\nassert(sqrt(49)==7)',mode)==''
        assert run('addm //math//\nmath\n.init()\nassert(math\n.sqrt(9)==3)',mode)==''
        assert run('addm //time// as .\n.init()\nassert(.time()>0)',mode)==''
        assert run('addm //alpha// as .\n.init()\naddm //math// as #default#\nmath.init()\nassert(.answer==42 AND sqrt(4)==2)',mode)==''
        assert run('from #selective# use {squareRoot(81)}',mode)=='' # expression result unused
        assert run('assert(from #selective# use {squareRoot(81)}==51)',mode)==''
        assert run('addm //package_dot// as .\n.init()\nassert(.answerPkg(41)==42)',mode)==''
        for src,err in [
            ('addm //math// as .\n.sqrt(9)','not initialized'),
            ('.sqrt(9)','undefined name .'),
            ('addm //math// as .\n.init(1)','init takes no arguments'),
            ('addm //alpha,clash// as .\n.init()', "conflicting symbol 'answer'"),
            ('addm //alpha// as .\n.init()\n._private()', 'unknown module member'),
            ('addm //alpha// as .\n.init()\nanswer', 'undefined name answer'),
            ('addm //alpha// as .\n.init()\naddm //math// as .\n.sqrt(4)', 'not initialized'),
        ]: run(src,mode,fail=err)
        worker='''addm //math// as .
.init()
addm //multitasks//
multitasks.init()
function work(x:(int);return:(float)):{return .sqrt(x)}
var id:(int)=multitasks.thread(work,(81,))
multitasks.start(id)
multitasks.join(id)
assert(multitasks.result(id)==9)
'''
        # Match existing worker tests' join/result API.
        assert run(worker,mode)==''
    # Selective import from a source-less LMC2 module.
    for fmt in ('1','2'):
        execute(['--compile',root/'selective.lmno','-o',root/'selective.lmc','--format',fmt],modes[0])
        (root/'selective.lmno').unlink()
        assert run('assert(from #selective# use {squareRoot(81)}==51)',modes[2])==''
        (root/'selective.lmno').write_text(fixture['selective'],encoding='utf-8')
        (root/'selective.lmc').unlink()
print(f'DOT_IMPORT_ORACLE_OK {n}')
