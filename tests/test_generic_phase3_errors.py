"""Generic call-store optimization must preserve argument/return failures and source lines."""
import os, subprocess, sys, tempfile
from pathlib import Path
exe=Path(sys.argv[1]).resolve()
cases={
 'wrong_return':('function bad(n:(int);return:(lst)):{return n+1}\nvar result:(any)=VOID\nresult=bad(2)\n','expected lst, got int',3),
 'bad_arg':('function f(n:(int);return:(int)):{return n+1}\nvar result:(int)=0\nresult=f("xyz")\n','expected int, got string',3),
 'undefined_arg':('function f(n:(int);return:(int)):{return n+1}\nvar result:(int)=0\nresult=f(not_defined)\n','undefined name not_defined',3),
 'unset_arg':('function f(n:(int);return:(int)):{return n+1}\nvar result:(int)=0\nvar missing:(int)\nresult=f(missing)\n','uninitialized variable missing',4),
 'const_dest':('function f(n:(int);return:(int)):{return n+1}\nconst result:(int)=0\nresult=f(3)\n','Cannot modify constant result',3),
 'divzero':('function f(n:(int);return:(int)):{return 2/%n}\nvar result:(int)=0\nresult=f(0)\n','ZeroDivisionError: division by zero',1),
}
with tempfile.TemporaryDirectory() as td:
    for name,(src,error,line) in cases.items():
        p=Path(td)/f'{name}.lmno';p.write_text(src,encoding='utf-8')
        r=subprocess.run([str(exe),str(p)],env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM='0',LUMINO_LVM_LOCAL='0'),capture_output=True,encoding='utf-8',timeout=15)
        assert r.returncode==1 and not r.stdout and error in r.stderr and f'at line {line}' in r.stderr,(name,r.returncode,r.stdout,r.stderr)
print('PHASE3_ERRORS_OK',len(cases))
