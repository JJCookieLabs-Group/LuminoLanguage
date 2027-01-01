"""Public #default# imports preserve explicit initialization and lexical scopes."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

engine = Path(sys.argv[1]).resolve()
modes = [('0', '0'), ('1', '0'), ('1', '1')]
strategies = [(), ('--cached-run',), ('--cached-run',), ('--disk-cache',),
              ('--incremental-run',), ('--lazy-run',), ('--lazy-run', '--cached-run'),
              ('--lazy-run', '--cached-run'), ('--low-memory',)]
n = 0
with tempfile.TemporaryDirectory(prefix='lumino-default-import-') as td:
    root = Path(td)
    fixture = {
        'alpha': '''from //beta// load {helper}
addm //gamma// as #default#
gamma.init()
const answer:(int)=42
var counter:(int)=0
function twice(x:(int);return:(int)):{return helper(x)+only(0)}
function _private(;return:(int)):{return 7}
class Box:{
    var value:(int)=0
    function init(value:(int);return:(VOID)):{self.value=value}
}
''',
        'beta': 'function helper(x:(int);return:(int)):{return x*2}\n',
        'gamma': 'function only(x:(int);return:(int)):{return x}\n',
        'clash': 'const answer:(int)=9\nconst before:(int)=2\n',
        'extension_pkg': '''addm //pkgExtension//
pkgExtension.init()
pkgExtension.defin("answerPkg",(x:(int)),return:(int)):{return x+1}
pkgExtension.defin("_secretPkg",(),return:(int)):{return 7}
pkgExtension.defin("spaced name",(),return:(int)):{return 8}
''',
        'extension_clash': '''addm //pkgExtension//
pkgExtension.init()
function duplicate(;return:(int)):{return 1}
pkgExtension.defin("duplicate",(),return:(int)):{return 2}
''',
        'selectiveclash': """addm //math// as #default#
math.init()
function pi(;return:(int)):{return 2}
function calculate(;return:(float)):{return sqrt(9)}
""",
        'selective': '''addm //math// as #default#
math.init()
function squareRoot(x:(int);return:(float)):{return sqrt(x)}
''',
    }
    for name, src in fixture.items():
        (root / f'{name}.lmno').write_text(src, encoding='utf-8')
    main = root/'main.lmno'
    def execute(args, vm='1', local='1', stdin=None):
        global n
        n += 1
        env = dict(os.environ, LUMINO_LEGACY='0', LUMINO_VM=vm, LUMINO_LVM_LOCAL=local,
                   LUMINO_CACHE_DIR=str(root/'cache'))
        return subprocess.run([str(engine), *map(str, args)], cwd=root, env=env,
                              input=stdin, encoding='utf-8', errors='replace', capture_output=True, timeout=30)
    def run(src, flags=(), mode=('1','1'), fail=None, stdin=None):
        main.write_text(src, encoding='utf-8')
        result = execute([main, *flags], *mode, stdin)
        if fail is None:
            assert result.returncode == 0, (src, flags, mode, result.stdout, result.stderr)
        else:
            assert result.returncode and fail in result.stderr, (src, flags, mode, fail, result.stdout, result.stderr)
        return result.stdout.strip()

    good = '''from //rescon// load {is_loaded,is_initialized}
addm //Console,math,alpha// as #default#
assert(is_loaded("math") AND NOT is_initialized("math"))
#[Console,math,alpha]#.init()
assert(is_initialized("math") AND sqrt(81)==9 AND pi==math.pi)
assert(answer==42 AND alpha.answer==42 AND twice(5)==10)
assert(counter==0)
counter=3
assert(alpha.counter==0)
dynamique b=Box(7)
assert(b.value==7)
addm //math// as #default#
math.init()
assert(sqrt(49)==7)
function inner(x:(int);return:(int)):{
    addm //beta// as #default#
    beta.init()
    return helper(x)
}
assert(inner(5)==10 AND inner(6)==12)
println("DEFAULT_OK")
'''
    for mode in modes:
        for flags in strategies:
            assert run(good, flags, mode) == 'DEFAULT_OK'
        # Default compact in-memory large source, including wildcard opcode.
        assert run('^'+'x'*70000+'^\n'+good, mode=mode) == 'DEFAULT_OK'
        for fmt in ('1','2'):
            target = root/f'main-{mode[0]}-{mode[1]}-{fmt}.lmc'
            result = execute(['--compile',main,'-o',target,'--format',fmt], *mode)
            assert result.returncode == 0, result.stderr
            assert execute(['--verify',target],*mode).returncode == 0
            assert 'IMPORT_DEFAULT' in execute(['--disassemble',target],*mode).stdout
            result = execute([target],*mode)
            assert result.returncode == 0 and result.stdout.strip() == 'DEFAULT_OK', result.stderr
        assert run('addm //Console// as #default#\nConsole.init()\nvar x:(int)=0\nscan(x)\nprintln(x)', mode=mode, stdin='25\n') == '25'
        assert run('function scan(x:(int);return:(int)):{return x+1}\nassert(scan(5)==6)', mode=mode) == ''
        assert run('assert(from #selective# use {squareRoot(81)}==9)',mode=mode)==''
        assert run('addm //extension_pkg// as #default#\nextension_pkg.init()\nassert(answerPkg(41)==42)\nassert(extension_pkg.pkgExtension.method("spaced name",())==8)\naddm //extension_pkg// as #default#\nassert(answerPkg(8)==9)',mode=mode)==''
        run('addm //extension_pkg// as #default#\nextension_pkg.init()\n_secretPkg()',mode=mode,fail='undefined name _secretPkg')
        run('addm //extension_clash// as #default#\nextension_clash.init()',mode=mode,fail="conflicting symbol 'duplicate'")
        # Two scope-local pkgExtension module objects share the same spelling.
        # Initializing another module cannot consume the root pending request.
        assert run('addm //pkgExtension// as #default#\naddm //extension_pkg//\nextension_pkg.init()\npkgExtension.init()\nassert(mode()==pkgExtension.mode())',mode=mode)==''
        run('from #selectiveclash# use {calculate()}',mode=mode,fail="conflicting symbol 'pi'")
        for source, err in (
            ('addm //math// as #default#\nsqrt(9)', 'undefined name sqrt'),
            ('addm //math// as #default#\nmath.sqrt(9)', 'not initialized'),
            ('var pi:(int)=1\naddm //math// as #default#\nmath.init()', "conflicting symbol 'pi'"),
            ('addm //alpha,clash// as #default#\n#[alpha,clash]#.init()', "conflicting symbol 'answer'"),
            ('addm //alpha// as #default#\nalpha.init()\nanswer=8', 'Cannot modify constant'),
            ('addm //alpha// as #default#\nalpha.init()\n_private()', 'undefined name _private'),
            ('addm //alpha// as #default#\nalpha.init()\nhelper(2)', 'undefined name helper'),
            ('addm //alpha// as #default#\nalpha.init()\nonly(2)', 'undefined name only'),
            ('addm //alpha//\nalpha.init()\nalpha.only(2)', 'unknown module member only'),
            ('function f(;return:(int)):{addm //math// as #default# math.init() return 1}\nassert(f()==1)\nsqrt(4)', 'undefined name sqrt'),
            ('var sqrt:(int)=7\nfunction f(;return:(int)):{addm //math// as #default# math.init() return 1}\nf()', "conflicting symbol 'sqrt'"),
            ('var math:(int)=7\naddm //math// as #default#', "conflicting symbol 'math'"),
        ):
            run(source, mode=mode, fail=err)
        atomic='''addm //alpha,clash// as #default#
alpha.init()
try:{clash.init()}except():{pass}
assert(answer==42)
before
'''
        run(atomic,mode=mode,fail='undefined name before')
        worker='''addm //math,Console// as #default#
#[math,Console]#.init()
addm //multitasks//
multitasks.init()
function work(x:(int);return:(float)):{return sqrt(x)+pi}
var id:(int)=multitasks.thread(work,(81,))
multitasks.start(id)
multitasks.join(id)
assert(multitasks.result(id)==9+pi)
'''
        assert run(worker,mode=mode)==''
    # Source-less modules use the exact same public/imported/private policy.
    for name in fixture:
        source=root/f'{name}.lmno'
        output=root/f'{name}.lmc'
        result=execute(['--compile',source,'-o',output])
        assert result.returncode==0,result.stderr
        source.unlink()
    for mode in modes:
        assert run(good,mode=mode)=='DEFAULT_OK'
        assert run('assert(from #selective# use {squareRoot(81)}==9)',mode=mode)==''
        assert run('addm //extension_pkg// as #default#\nextension_pkg.init()\nassert(answerPkg(41)==42)',mode=mode)==''
        run('addm //alpha// as #default#\nalpha.init()\nhelper(2)', mode=mode,fail='undefined name helper')
print('DEFAULT_IMPORT_OK',n)
