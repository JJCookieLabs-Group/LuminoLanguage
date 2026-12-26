"""Paired same-binary Runtime reuse opt-in/opt-out benchmark."""
import json, os, re, statistics, subprocess, sys, tempfile
from pathlib import Path
exe=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).resolve();out.mkdir(parents=True,exist_ok=True)
common='''
addm //Console, multitasks, time//
#[Console, multitasks, time]#.init()
function simple(n:(int); return:(int)):{return n+1}
'''
heavy='''
addm //math,random//
#[math,random]#.init()
function cached(n:(int); return:(int)):{
    random.seed(n)
    var r:(float)=random.random()
    assert(r>=0 AND r<1)
    return math.sqrt(81).int+n
}
'''
def body(func,offset):
 return f'''
var start:(float)=time.start()
var total:(int)=0
for(var i:(int)=0,i<1000,i++):{{
    var t:(int)=multitasks.thread({func},(i,))
    multitasks.start(t)
    multitasks.join(t)
    total+=multitasks.result(t)
    multitasks.release(t)
}}
var spent:(float)=time.end(start)
assert(total=={999*1000//2+offset*1000})
assert(multitasks.poolSize()==1)
Console.println("REUSE_TIME ",spent)
'''
rows=[]
with tempfile.TemporaryDirectory() as tmp:
 path=Path(tmp)/"benchmark.lmno"
 for case,source in (("tiny",common+body("simple",1)),("native_functions",common+heavy+body("cached",9))):
  path.write_text(source,encoding="utf-8")
  for vm in ("1","0"):
   samples={"off":[],"on":[]}
   def run(mode):
    env=dict(os.environ,LUMINO_LEGACY="0",LUMINO_VM=vm,LUMINO_MULTITASKS_POOL_SIZE="1",LUMINO_MULTITASKS_RUNTIME_REUSE="1" if mode=="on" else "0")
    r=subprocess.run([str(exe),str(path)],cwd=path.parent,env=env,capture_output=True,encoding="utf-8",timeout=120)
    if r.returncode:raise RuntimeError(f"{mode}: {r.returncode} {r.stdout} {r.stderr}")
    m=re.search(r"^REUSE_TIME (\S+)$",r.stdout,re.M)
    if not m:raise RuntimeError(r.stdout)
    return float(m[1])
   run("off");run("on")
   for i in range(7):
    for mode in ("off","on") if i%2==0 else ("on","off"):samples[mode].append(run(mode))
   med={k:statistics.median(v) for k,v in samples.items()}
   row=dict(case=case,vm=int(vm),median_s=med,speedup=med["off"]/med["on"],samples=samples)
   rows.append(row);print("REUSE_SUMMARY",json.dumps(row),flush=True)
   (out/"reuse_results.json").write_text(json.dumps(rows,indent=2))
print("REUSE_COMPLETE",len(rows),flush=True)
