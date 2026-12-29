"""Measure calls to codeExtension in isolation; all times exclude startup."""
import json
import os
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile

engine=Path(sys.argv[1]).resolve()
n=int(sys.argv[2]) if len(sys.argv)>2 else 200000
repeats=int(sys.argv[3]) if len(sys.argv)>3 else 5
args=["--first","one","two","three","four","five","six","--last"]
cases=[
    ("baseline_int", "int", "8", "r==8"),
    ("argc", "int", "codeExtension.argc()", "r==8"),
    ("arg", "string", "codeExtension.arg(0)", 'r=="--first"'),
    ("hasArg_first", "bool", 'codeExtension.hasArg("--first")', "r"),
    ("hasArg_last", "bool", 'codeExtension.hasArg("--last")', "r"),
    ("hasArg_missing", "bool", 'codeExtension.hasArg("--missing")', "NOT r"),
    ("args", "any", "codeExtension.args()", "r.len()==8"),
    ("entry", "string", "codeExtension.entry()", 'r!=""'),
    ("executable", "string", "codeExtension.executable()", 'r!=""'),
    ("cwd", "string", "codeExtension.cwd()", 'r!=""'),
    ("version", "string", "codeExtension.version()", 'r=="2.6.3-dev2"'),
    ("mode", "string", "codeExtension.mode()", 'r=="source"'),
    ("isCompiled", "bool", "codeExtension.isCompiled()", "NOT r"),
    ("direct_function", "int", "addOne(i)", "r==N"),
    ("method", "int", 'codeExtension.method("addOne",(i,))', "r==N"),
]
init={"int":"0","string":'""',"bool":"FALSE","any":"0"}
with tempfile.TemporaryDirectory() as td:
    src=Path(td)/"bench.lmno"
    common="""addm //Console, codeExtension, rescon//
#[Console, codeExtension, rescon]#.init()
function addOne(x:(int);return:(int)):{return x+1}
codeExtension.defin("addOne",(x:(int)),return:(int)):{return x+1}
"""
    for mode in ("generic","optimized"):
        for name,typ,expr,correct in cases:
            src.write_text(common+f"""
var N:(int)={n}
var r:({typ})={init[typ]}
var i:(int)=0
var begin:(float)=rescon.elapsed()
for (i:(int)=0,i<N,i++):{{
    r={expr}
}}
var duration:(float)=rescon.elapsed()-begin
assert({correct})
Console.println(duration)
Console.println(rescon.vm_loops())
Console.println(rescon.lvm_generic_loops())
""",encoding="utf-8")
            env=dict(os.environ,LUMINO_LEGACY="0",LUMINO_VM="0" if mode=="generic" else "1")
            times=[]; loops=[]
            for rep in range(repeats+1):
                p=subprocess.run([str(engine),str(src),*args],cwd=td,env=env,capture_output=True,text=True,encoding="utf-8",timeout=60)
                if p.returncode:raise RuntimeError((name,p.stdout,p.stderr))
                elapsed,opt,gen=p.stdout.strip().splitlines()
                if rep:
                    times.append(float(elapsed));loops.append([int(opt),int(gen)])
            median=statistics.median(times)
            print(json.dumps({"mode":mode,"name":name,"n":n,"median_ms":median*1000,"ns_per_call":median/n*1e9,"loops":loops[0],"min_ms":min(times)*1000,"max_ms":max(times)*1000}),flush=True)
