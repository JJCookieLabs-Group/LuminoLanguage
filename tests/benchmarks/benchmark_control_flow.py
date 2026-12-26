#!/usr/bin/env python3
"""Top-level control-flow benchmark: independent Python oracle, no calls in timed loops."""
import argparse, json, os, re, statistics, subprocess, tempfile, random
from pathlib import Path
N=100000
cases={}
def add(name,setup,body,expected,iterations):
 cases[name]=(setup,body,expected,iterations)
v=0
for i in range(N):
 x=i%97
 if (x%2==0 and x%3!=0) or (x>60 and x<80):v+=x
 elif x<10 or (x%5==0 and x%7!=0):v-=x
 else:v+=1
add("compound_conditions","var total:(int)=0\nvar x:(int)=0",f'''for(var i:(int)=0,i<{N},i++):{{
 x=i%97
 if ((x%2==0 AND x%3!=0) OR (x>60 AND x<80)):{{total+=x}}
 else(if(x<10 OR (x%5==0 AND x%7!=0))):{{total-=x}}
 else():{{total++}}
}}''',v,N)
v=0
for i in range(320):
 for j in range(320):
  if ((i+j)%3==0 and (i*j)%7!=0) or (i>100 and j<50):v+=i+j
  elif i%5==0 and j%2!=0:v-=j
  else:v+=1
add("nested_for", "var total:(int)=0",'''for(var i:(int)=0,i<320,i++):{
 for(var j:(int)=0,j<320,j++):{
  if (((i+j)%3==0 AND (i*j)%7!=0) OR (i>100 AND j<50)):{total+=i+j}
  else(if(i%5==0 AND j%2!=0)):{total-=j}
  else():{total++}
 }
}''',v,320*320)
v=0;i=0;iters=0
while i<N:
 i+=1;iters+=1
 if i%7==0 or (i%11==0 and i%3!=0):continue
 if i>98000 and i%13==0:break
 if i%2==0 and i%5!=0:v+=i%100
 else:v-=i%17
add("while_break_continue","var total:(int)=0\nvar i:(int)=0",f'''while(i<{N}):{{
 i++
 if (i%7==0 OR (i%11==0 AND i%3!=0)):{{continue}}
 if (i>98000 AND i%13==0):{{break}}
 if (i%2==0 AND i%5!=0):{{total+=i%100}}
 else():{{total-=i%17}}
}}''',v,iters)
v=0
for a in range(32):
 for b in range(40):
  for c in range(80):
   if (a+b+c)%5==0 or (a%3==0 and b%2!=0):continue
   if a*b+c>1000:break
   if (a+c)%4==0 and not b%7==0:v+=a+b+c
   else:v+=1
add("triple_nested", "var total:(int)=0",'''for(var a:(int)=0,a<32,a++):{
 for(var b:(int)=0,b<40,b++):{
  for(var c:(int)=0,c<80,c++):{
   if ((a+b+c)%5==0 OR (a%3==0 AND b%2!=0)):{continue}
   if (a*b+c>1000):{break}
   if ((a+c)%4==0 AND NOT (b%7==0)):{total+=a+b+c}
   else():{total++}
  }
 }
}''',v,32*40*80)
v=0
for i in range(N):
 if i%7!=0 and 100//(i%7)>20:v+=1
 if i%11==0 or 100//(i%11)>11:v+=2
add("short_circuit","var total:(int)=0",f'''for(var i:(int)=0,i<{N},i++):{{
 if (i%7!=0 AND 100/%(i%7)>20):{{total++}}
 if (i%11==0 OR 100/%(i%11)>11):{{total+=2}}
}}''',v,N)
v=1
for i in range(N):
 if (v%3==0 and i%2!=0) or (v>500000 and i%5==0):v=(v*3+i)%1000003
 else:v=(v*17+i)%1000003
add("dependent_recurrence","var total:(any)=1",f'''for(var i:(int)=0,i<{N},i++):{{
 if ((total%3==0 AND i%2!=0) OR (total>500000 AND i%5==0)):{{total=(total*3+i)%1000003}}
 else():{{total=(total*17+i)%1000003}}
}}''',v,N)
HEAD='addm //time, rescon, Console//\n#[time,rescon,Console]#.init()\n'
def program(setup,body,expected):
 return HEAD+setup+'\nvar bi:(int)=rescon.lvm_instructions()\nvar bg:(int)=rescon.lvm_generic_loops()\nvar bo:(int)=rescon.vm_loops()\nvar t:(float)=time.start()\n'+body+'\nvar elapsed:(float)=time.end(t)*1000\nvar ins:(int)=rescon.lvm_instructions()-bi\nvar gen:(int)=rescon.lvm_generic_loops()-bg\nvar opt:(int)=rescon.vm_loops()-bo\n'+f'assert(total=={expected})\nConsole.println("RESULT ",total," ",elapsed," ",ins," ",gen," ",opt)\n'
def run(exe,path,vm,loc,expected):
 p=subprocess.run([str(exe),str(path)],env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM=vm,LUMINO_LVM_LOCAL=loc,LUMINO_CLVS='1'),capture_output=True,encoding='utf-8',timeout=120,check=False)
 if p.returncode:raise RuntimeError(f'{path.name} {exe}: {p.stdout} {p.stderr}')
 m=re.search(r'^RESULT (-?\d+) ([\d.eE+-]+) (\d+) (\d+) (\d+)$',p.stdout,re.M)
 if not m:raise RuntimeError(p.stdout)
 val,ms,ins,gen,opt=m.groups();assert int(val)==expected,(path,val,expected)
 if vm=='0':assert int(opt)==0,(path,opt)
 return dict(result=int(val),ms=float(ms),instructions=int(ins),generic_loops=int(gen),optimized_loops=int(opt))
def main():
 a=argparse.ArgumentParser();a.add_argument("baseline",type=Path);a.add_argument("candidate",type=Path);a.add_argument("--samples",type=int,default=5);a.add_argument("--out",type=Path,default=Path("control-flow-results.json"));a.add_argument("--cases-dir",type=Path,default=Path("control-flow-cases"));q=a.parse_args()
 try:os.sched_setaffinity(0,{min(os.sched_getaffinity(0))})
 except (OSError,AttributeError):
  if os.name=="nt":
   import ctypes
   from ctypes import wintypes
   k=ctypes.WinDLL("kernel32",use_last_error=True)
   k.GetCurrentProcess.restype=wintypes.HANDLE
   k.GetProcessAffinityMask.argtypes=[wintypes.HANDLE,ctypes.POINTER(ctypes.c_size_t),ctypes.POINTER(ctypes.c_size_t)]
   k.SetProcessAffinityMask.argtypes=[wintypes.HANDLE,ctypes.c_size_t]
   process=k.GetCurrentProcess();pm=ctypes.c_size_t();sm=ctypes.c_size_t()
   if k.GetProcessAffinityMask(process,ctypes.byref(pm),ctypes.byref(sm)) and pm.value:
    k.SetProcessAffinityMask(process,pm.value & -pm.value)
 q.cases_dir.mkdir(exist_ok=True,parents=True);bins={"baseline_generic":(q.baseline.resolve(),"0","0"),"candidate_generic":(q.candidate.resolve(),"0","0"),"candidate_typed":(q.candidate.resolve(),"1","0"),"candidate_optimized":(q.candidate.resolve(),"1","1"),"baseline_optimized":(q.baseline.resolve(),"1","1")}
 result={}
 for name,(setup,body,expected,iterations) in cases.items():
  p=(q.cases_dir/(name+".lmno")).resolve();p.write_text(program(setup,body,expected),encoding="utf-8")
  for exe,vm,loc in bins.values():run(exe,p,vm,loc,expected)
  samples={k:[] for k in bins}
  for rep in range(q.samples):
   order=list(bins);random.Random(2610+rep).shuffle(order)
   for label in order:samples[label].append(run(*bins[label][:1],p,*bins[label][1:],expected))
  med={name:statistics.median(r["ms"] for r in rows) for name,rows in samples.items()}
  result[name]={"expected":expected,"max_iterations":iterations,"medians_ms":med,"samples":samples}
  q.out.write_text(json.dumps(result,indent=2));print(name,expected,med,flush=True)
if __name__=="__main__":main()
