"""Same-machine, paired random-order alpha2 benchmarks using checked results."""
import json, os, re, statistics, subprocess, sys, tempfile
from pathlib import Path
baseline,candidate=(Path(x).resolve() for x in sys.argv[1:3])
output=Path(sys.argv[3]).resolve()
output.mkdir(parents=True,exist_ok=True)
HEADER='addm //Console,time,rescon//\n#[Console,time,rescon]#.init()\n'
CASES={
 "ascii_append_len": ('var s:(string)=""\nvar total:(int)=0',
  'for(var i:(int)=0,i<30000,i++):{s+="abcd" total+=s.len()}',
  'assert(s.len()==120000 AND total==1800060000 AND s[-1]=="d")'),
 "unicode_append_len": ('var s:(string)=""\nvar total:(int)=0',
  'for(var i:(int)=0,i<20000,i++):{s+="é漢🙂" total+=s.len()}',
  'assert(s.len()==60000 AND total==600030000 AND s[-1]=="🙂")'),
 "append_assignment": ('var s:(string)=""',
  'for(var i:(int)=0,i<50000,i++):{s=s+"ab"}',
  'assert(s.len()==100000 AND s[-1]=="b")'),
 "format": ('var total:(int)=0\nvar s:(string)=""',
  r'for(var i:(int)=0,i<200000,i++):{s="é\f{i%10}🙂\f{TRUE}" total+=s.len()}',
  'assert(total==1400000 AND s=="é9🙂TRUE")'),
 "integer_control": ('var x:(int)=0',
  'for(var i:(int)=0,i<3000000,i++):{x=(x+i)%1000003}',
  f'assert(x=={(3000000*2999999//2)%1000003})'),
 "dict_control": ('dict d\nfor(var i:(int)=0,i<20000,i++):{d[i]=i}',
  'for(var j:(int)=0,j<5,j++):{for(var i:(int)=0,i<20000,i++):{d[i]=d[i]+1}}',
  'assert(d[0]==5 AND d[19999]==20004 AND d.len()==20000)'),
 "call_control": ('function f(x:(int); return:(int)):{return x+1}\nvar total:(int)=0',
  'for(var i:(int)=0,i<200000,i++):{total+=f(i)}',
  'assert(total==20000100000)'),
}
def run(exe,path,source,mode):
 path.write_text(HEADER+source,encoding="utf-8")
 env=dict(os.environ,LUMINO_LEGACY="0",LUMINO_VM=str(mode))
 r=subprocess.run([str(exe),str(path)],cwd=path.parent,env=env,capture_output=True,encoding="utf-8",timeout=120)
 if r.returncode:raise RuntimeError(f"{exe} {r.returncode}: {r.stdout} {r.stderr}")
 m=re.search(r"^SPEED (\S+) (\d+) (\d+)$",r.stdout,re.M)
 if not m:raise RuntimeError(r.stdout)
 return {"seconds":float(m[1]),"optimized_loops":int(m[2]),"generic_loops":int(m[3])}
rows=[]
with tempfile.TemporaryDirectory() as d:
 path=Path(d)/"test.lmno"
 for name,(setup,body,check) in CASES.items():
  for mode in (1,0):
   # Baseline generic append of large strings is intentionally measured
   # at the same size, with a bounded subprocess timeout.
   count=7 if mode else 11
   source=setup+'\nvar started:(float)=time.start()\n'+body+'\nvar spent:(float)=time.end(started)\n'+check+'\nConsole.println("SPEED ",spent," ",rescon.vm_loops()," ",rescon.lvm_generic_loops())\n'
   samples={"baseline":[],"candidate":[]}
   # Warm each executable separately and balance execution order across more pairs.
   run(baseline,path,source,mode)
   run(candidate,path,source,mode)
   for i in range(count):
    order=[("baseline",baseline),("candidate",candidate)]
    if i%2:order.reverse()
    for key,exe in order:samples[key].append(run(exe,path,source,mode))
   median={k:statistics.median(v["seconds"] for v in group) for k,group in samples.items()}
   item=dict(case=name,vm=mode,median_s=median,speedup=median["baseline"]/median["candidate"],samples=samples)
   item["paired_speedups"]=[a["seconds"]/b["seconds"] for a,b in zip(samples["baseline"],samples["candidate"])]
   rows.append(item);print("SPEED_SUMMARY",json.dumps(item),flush=True)
   (output/"speed_results.json").write_text(json.dumps(rows,indent=2))
print("SPEED_COMPLETE",len(rows),flush=True)
