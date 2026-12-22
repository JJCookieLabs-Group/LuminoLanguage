"""Integration tests for eager, selective from-load imports."""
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
with tempfile.TemporaryDirectory() as d:
    p = pathlib.Path(d) / "main.lmno"
    (p.parent / "fixture.lmno").write_text(fixture, encoding="utf-8")
    (p.parent / "lazyfixture.lmno").write_text(
        "from //math// load {sqrt, pi}\nvar answer:(float)=sqrt(81)\n", encoding="utf-8")
    def run(code, check=False, generic=False):
        p.write_text(code, encoding="utf-8")
        env = os.environ.copy()
        if generic:
            env["LUMINO_VM"] = "0"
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
print(f"FROM_LOAD_OK {len(invalid)} syntax rejections + {2*(len(positive)+len(negative))} runtime cases")
