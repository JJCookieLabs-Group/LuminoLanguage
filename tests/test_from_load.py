"""Integration tests for eager from-load and direct lazy from-use imports."""
import os
import pathlib
import subprocess
import sys
import tempfile

exe = pathlib.Path(sys.argv[1]).resolve()

invalid = [
    "from //// load {pi}",
    "from //math,time// load {pi}",
    "from //math// load {}",
    "from //math// load {pi,pi}",
    "from //math// load {_private}",
    "from //math// load {sqrt(9)}",
    "from //math// load {pi e}",
    "from //math// use {pi}",
    "from #math# load {pi}",
    "var x = from //math// load {pi}",
    "var x = from ## use {pi}",
    "var x = from #1math# use {pi}",
]
fixture = """
addm //lumlan//
lumlan.init()
var counter:(int)=0
var _secret:(int)=7
lumlan.defin("increment",(),return:(int)):{
    counter++
    return counter
}
lumlan.defin("twice",(x:(int)),return:(int)):{
    return x*2
}
"""
positive = [
    '''from //math// load {sqrt, pi,}
from //lumlan// load {cprint}
assert(sqrt(81)==9)
assert(pi>3)
cprint("OK")''',
    '''from //fixture// load {increment, twice}
assert(increment()==1)
assert(function("increment",())==2)
assert(twice(9)==18)
addm //fixture//
fixture.init()
assert(fixture.increment()==3)''',
    '''from //rescon// load {is_loaded, is_initialized}
assert(NOT is_loaded("math"))
addm //math//
assert(NOT is_initialized("math"))
from //math// load {pi}
assert(is_initialized("math"))
assert(pi==math.pi)''',
    '''from //rescon// load {is_initialized}
addm //lazyfixture//
assert(NOT is_initialized("math"))
var answer:(float)=from #lazyfixture# use {answer}
assert(answer==9)
assert(is_initialized("math"))
assert(NOT is_initialized("lazyfixture"))''',
    '''for (var i:(int)=0,i<3,i++):{
    from //math// load {sqrt}
    assert(sqrt(25)==5)
}''',
]
negative = [
    ('from //math// load {missing}', 'unknown module member'),
    ('from //unknown_module_abc// load {foo}', 'module not found'),
    ('var pi:(int)=1\nfrom //math// load {pi}', 'already declared'),
    ('from //math// load {sqrt}\nmath.sqrt(9)', 'undefined name math'),
    ('from //math// load {sqrt}\npi', 'undefined name pi'),
    ('''try:{
    from //math// load {sqrt,missing}
}except():{
    pass
}
sqrt(9)''', 'undefined name sqrt'),
    ('''if (TRUE):{
    from //math// load {sqrt}
}
sqrt(9)''', 'undefined name sqrt'),
]
# Default 2.6 syntax: use does not require addm and never binds the module.
direct_positive = [
    """from //rescon// load {is_loaded,is_initialized}
assert(NOT is_loaded("math"))
assert(from #math# use {sqrt(81)}==9)
assert(from #math# use {pi}>3)
assert(is_loaded("math"))
assert(NOT is_initialized("math"))
from //math// load {sqrt as root}
assert(is_initialized("math"))
assert(root(49)==7)
from #Console# use {println(root(64))}""",
    """from //rescon// load {is_initialized}
assert(from #strictfixture# use {twice(21)}==42)
assert(NOT is_initialized("strictfixture"))
assert(from #strictfixture# use {twice(8)}==16)""",
    """assert(from #strict_lazy# use {answer}==9)
assert(from #strict_nested# use {answer}==9)""",
    """addm //math// as //m//
addm //strictfixture// as //fixtureAlias//
assert(from #m# use {sqrt(36)}==6)
assert(from #fixtureAlias# use {twice(21)}==42)""",
    """function calc(x:(int);return:(float)):{
    return from #math# use {sqrt(x)}
}
assert(calc(64)==8)""",
    """assert(from #lazy_alias# use {answer}==9)""",
    """from //math// load {sqrt}
assert(sqrt(49)==7)
assert(from #math# use {sqrt(25)}==5)""",
]
direct_negative = [
    ('assert(from #math# use {sqrt(9)}==3)\nmath.sqrt(9)', 'undefined name math'),
    ('var math:(int)=7\nfrom #math# use {pi}', 'expected module'),
    ('var math:(any)\nfrom #math# use {pi}', 'uninitialized variable math'),
    ('from #unknown_module_abc# use {x}', 'module not found'),
    ('from #strictfixture# use {_secret}', 'private module member'),
    ('from #strictfixture# use {missing}', 'unknown module member'),
    ('from #bad_lazy_alias# use {answer}', 'module not found: no_such_module'),
    ('from #cycle_a# use {answer}', 'circular dependency'),
    ('from #lumlan# use {cprint("x")}', 'lumlan replaced'),
]
with tempfile.TemporaryDirectory() as d:
    p = pathlib.Path(d) / "main.lmno"
    (p.parent / "fixture.lmno").write_text(fixture, encoding="utf-8")
    (p.parent / "lazyfixture.lmno").write_text(
        "from //math// load {sqrt, pi}\nvar answer:(float)=sqrt(81)\n", encoding="utf-8")
    for name, code in {
        "strictfixture": "var _secret:(int)=7\nvar bad=1/0\nfunction twice(x:(int);return:(int)):{return x*2}\n",
        "strict_lazy": "from //math// load {sqrt}\nvar answer:(float)=sqrt(81)\n",
        "strict_nested": "var answer:(float)=from #math# use {sqrt(81)}\n",
        "lazy_alias": "addm //math// as //m//\nvar answer:(float)=from #m# use {sqrt(81)}\n",
        "bad_lazy_alias": "addm //no_such_module// as //math//\nvar answer:(float)=from #math# use {sqrt(81)}\n",
        "cycle_a": "var answer=from #cycle_b# use {answer}\n",
        "cycle_b": "var answer=from #cycle_a# use {answer}\n",
    }.items():
        (p.parent / (name + ".lmno")).write_text(code, encoding="utf-8")
    def run(code, check=False, generic=False, legacy=True):
        p.write_text(code, encoding="utf-8")
        env = os.environ.copy()
        env["LUMINO_LEGACY"] = "1" if legacy else "0"
        env["LUMINO_VM"] = "0" if generic else "1"
        return subprocess.run([str(exe), *(["check"] if check else []), str(p)],
                              cwd=d, capture_output=True, text=True, timeout=15, env=env)
    for code in invalid:
        r = run(code, check=True)
        assert r.returncode != 0, (code, r.stdout, r.stderr)
    for generic in (False, True):
        for code in positive:
            r = run(code, generic=generic)
            assert r.returncode == 0, (code, r.stdout, r.stderr)
        for code, error in negative:
            r = run(code, generic=generic)
            assert r.returncode != 0 and error in r.stderr, (code, r.stdout, r.stderr)
        for code in direct_positive:
            r = run(code, generic=generic, legacy=False)
            assert r.returncode == 0, (code, r.stdout, r.stderr)
        for code, error in direct_negative:
            r = run(code, generic=generic, legacy=False)
            assert r.returncode != 0 and error in r.stderr, (code, r.stdout, r.stderr)
print(f"FROM_USE_DIRECT_OK {2*(len(direct_positive)+len(direct_negative))} strict runtime cases")
print(f"FROM_LOAD_OK {len(invalid)} syntax rejections + {2*(len(positive)+len(negative))} runtime cases")
