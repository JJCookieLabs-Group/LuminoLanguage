"""Differential contracts for guarded codeExtension loops, source and LMC2."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

engine=Path(sys.argv[1]).resolve()
prelude="""addm //Console, codeExtension, rescon//
#[Console, codeExtension, rescon]#.init()
"""
tests={
"argc":'''var r:(int)=0
for (i:(int)=0,i<100,i++):{r=codeExtension.argc()}
assert(r==3)
assert(rescon.vm_loops()+rescon.lvm_generic_loops()>0)
''',
"alias":'''addm //codeExtension// as //ce//
ce.init()
var r:(string)=""
for (i:(int)=0,i<3,i++):{r=ce.arg(i)}
assert(r=="last")
''',
"descending":'''var r:(string)=""
for (i:(int)=2,i>=0,i--):{r=codeExtension.arg(i)}
assert(r=="first")
''',
"method":'''codeExtension.defin("plus",(x:(int)),return:(int)):{return x+1}
var r:(int)=0
for(i:(int)=0,i<100,i++):{r=codeExtension.method("plus",(i,))}
assert(r==100)
''',
"destination_argument":'''codeExtension.defin("plus",(x:(int)),return:(int)):{return x+1}
var r:(int)=0
for(i:(int)=0,i<100,i++):{r=codeExtension.method("plus",(r,))}
assert(r==100)
''',
"bigint_fallback":'''codeExtension.defin("plus",(x:(int)),return:(int)):{return x+1}
var r:(int)=9223372036854775807
for(i:(int)=0,i<3,i++):{r=codeExtension.method("plus",(r,))}
assert(r==9223372036854775810)
''',
"fresh_lists":'''var r:(any)=[]
list old:(any)=r
for(i:(int)=0,i<5,i++):{r=codeExtension.args()}
assert(old.len()==0)
r.append("local")
assert(codeExtension.args().len()==3)
assert(r.len()==4)
''',
"side_effects":'''var count:(global int)=0
codeExtension.defin("inc",(),return:(int)):{count++;return count}
var r:(int)=0
for(i:(int)=0,i<10,i++):{r=codeExtension.method("inc",())}
assert(r==10)
assert(count==10)
''',
"captures":'''var r:(int)=0
codeExtension.defin("next",(),return:(int)):{return r+1}
for(i:(int)=0,i<10,i++):{r=codeExtension.method("next",())}
assert(r==10)
''',
"empty":'''var r:(int)=42
for(i:(int)=0,i<0,i++):{r=codeExtension.method("missing",())}
assert(r==42)
''',
"shadow":'''class Mock:{
function argc(;return:(int)):{return 97}
}
var mock:(any)=Mock()
var r:(int)=0
for(i:(int)=0,i<20,i++):{r=mock.argc()}
assert(r==97)
''',
"bound_depends_on_destination":'''var r:(int)=10
for(i:(int)=0,i<r,i++):{r=codeExtension.argc()}
assert(r==3)
''',

}
# The primary error suite also checks invalid indices and arities outside loops.
# Observe error status directly rather than rely on catch syntax.
errors={
"out_of_range":'var r:(string)=""\nfor(i:(int)=0,i<8,i++):{r=codeExtension.arg(i)}\n',
"wrong_type":'var r:(int)=0\nfor(i:(int)=0,i<8,i++):{r=codeExtension.argc(1)}\n',
"missing_method":'var r:(int)=0\nfor(i:(int)=0,i<8,i++):{r=codeExtension.method("missing",())}\n',
}
passed=0
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    for name,code in {**tests,**errors}.items():
        src=root/(name+".lmno");src.write_text(prelude+code,encoding="utf-8")
        lmc=src.with_suffix(".lmc")
        cp=subprocess.run([str(engine),"--compile",str(src)],capture_output=True,text=True,encoding="utf-8",timeout=30)
        assert cp.returncode==0,(name,cp.stdout,cp.stderr)
        for vm in ("0","1"):
            for path in (src,lmc):
                r=subprocess.run([str(engine),str(path),"first","middle","last"],cwd=root,env=dict(os.environ,LUMINO_LEGACY="0",LUMINO_VM=vm),capture_output=True,text=True,encoding="utf-8",timeout=30)
                assert r.returncode==(1 if name in errors else 0),(name,vm,path.suffix,r.returncode,r.stdout,r.stderr)
                if name in errors:assert "LuminoError:" in r.stderr,(name,r.stderr)
                passed+=1
                print("PASS",name,vm,path.suffix,flush=True)
print("CODE_EXTENSION_FAST_COMPLETE",passed)
