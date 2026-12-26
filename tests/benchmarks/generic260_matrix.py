#!/usr/bin/env python3
"""Lumino 2.6.0 microbenchmark. Same binary, three VM configurations, independent Python oracles."""
import argparse, json, os, re, statistics, subprocess, sys, tempfile, time, random
from pathlib import Path
N=100000
M=30000
cases={}
def add(name,setup,body,verify,n=N):cases[name]=(setup,body,verify,n)
def rec(n):
 x=1
 for i in range(n):x=(x*17+i)%1000003
 return x
def br(n):
 x=0
 for i in range(n):
  x+=i
  if x>1000000:x=2000000-x
 return x
def fprec(n):
 x=.5
 for i in range(n):x=x*.99999+(i%97)*.00001
 return x
add('while_int','var x:(int)=0',f'while(x<{N}):{{x++}}',f'assert(x=={N})')
add('for_int','var x:(int)=0',f'for(i:(int)=0,i<{N},i++):{{x+=i}}',f'assert(x=={N*(N-1)//2})')
add('int_recurrence','var x:(int)=1',f'for(i:(int)=0,i<{N},i++):{{x=(x*17+i)%1000003}}',f'assert(x=={rec(N)})')
add('any_recurrence','var x:(any)=1',f'for(i:(int)=0,i<{N},i++):{{x=(x*17+i)%1000003}}',f'assert(x=={rec(N)})')
add('float_recurrence','var x:(float)=0.5',f'for(i:(int)=0,i<{N},i++):{{x=x*0.99999+(i%97)*0.00001}}',f'assert(math.fabs(x-{fprec(N):.17g})<0.000000001)')
add('branch','var x:(int)=0',f'for(i:(int)=0,i<{N},i++):{{x+=i if(x>1000000):{{x=2000000-x}}}}',f'assert(x=={br(N)})')
add('scope_decl','var x:(int)=0',f'for(i:(int)=0,i<{N},i++):{{var y:(int)=i+1 x+=y}}',f'assert(x=={N*(N+1)//2})')
add('function_call','function step(x:(int),i:(int);return:(int)):{return (x*17+i)%1000003}\nvar x:(int)=1',f'for(i:(int)=0,i<{N},i++):{{x=step(x,i)}}',f'assert(x=={rec(N)})')
add('nested_function','function calc(n:(int);return:(int)):{var x:(int)=0 for(i:(int)=0,i<n,i++):{x+=i} return x}\nvar x:(int)=0',f'for(i:(int)=0,i<{M},i++):{{x+=calc(20)}}',f'assert(x=={M*190})',M)
add('bigint_arithmetic','var x:(int)=2**150',f'for(i:(int)=0,i<{M},i++):{{x+=i}}',f'assert(x=={2**150+M*(M-1)//2})',M)
add('list_append','list a',f'for(i:(int)=0,i<{N},i++):{{a.append(i)}}',f'assert(a.len()=={N} AND a[0]==0 AND a[{N-1}]=={N-1})')
add('list_index',f'list a=[1,2,3,4,5,6,7,8]\nvar x:(int)=0',f'for(i:(int)=0,i<{N},i++):{{x+=a[i%8]}}',f'assert(x=={N//8*36})')
add('foreach_int',f'list a\nfor(i:(int)=0,i<{N},i++):{{a.append(i)}}\nvar x:(int)=0','for(v:(int) in a):{x+=v}',f'assert(x=={N*(N-1)//2})')
add('foreach_copy',f'list a\nfor(i:(int)=0,i<{N},i++):{{a.append(i)}}\nlist b','for(v:(int) in a):{b.append(v)}','assert(a==b)')
add('dict_index','dict d={1:2,2:4,3:6,4:8}\nvar x:(int)=0',f'for(i:(int)=0,i<{N},i++):{{x+=d[i%4+1]}}',f'assert(x=={N*5})')
add('dict_str_index','dict d={"a":2,"b":4,"c":6,"d":8}\nlist keys=["a","b","c","d"]\nvar x:(int)=0',f'for(i:(int)=0,i<{N},i++):{{x+=d[keys[i%4]]}}',f'assert(x=={N*5})')
add('dict_insert','dict d',f'for(i:(int)=0,i<{N},i++):{{d[i]=i+1}}',f'assert(d.len()=={N} AND d[0]==1 AND d[{N-1}]=={N})')
add('set_contains','var s:(set)=set([0,2,4,6,8])\nvar x:(int)=0',f'for(i:(int)=0,i<{N},i++):{{if(i%10 in s):{{x++}}}}',f'assert(x=={N//2})')
add('string_format','var x:(int)=0',f'for(i:(int)=0,i<{N},i++):{{var st:(string)="lumino\\f{{i%1000}}" x+=st.len()}}',f'assert(x=={sum(len("lumino"+str(i%1000)) for i in range(N))})')
add('unicode_scan','var st:(string)="Lumino 中文 café 🙂"*1000\nvar x:(int)=0','for(c:(char) in st):{if(c in "aeiouyAEIOUY"):{x++}}','assert(x==4000)',16000)
add('class_method','class Counter:{var value:(int)=0 function inc(;return:(VOID)):{self.value++}}\ndynamique c=Counter()',f'for(i:(int)=0,i<{M},i++):{{c.inc()}}',f'assert(c.value=={M})',M)
add('mixed_any','list a=[1,"x",TRUE,1.5]\nvar n:(int)=0',f'for(i:(int)=0,i<{N},i++):{{dynamique v=a[i%4] if(v.type()=="int"):{{n++}}}}',f'assert(n=={N//4})')
HEAD='addm //time, rescon, Console, math//\n#[time,rescon,Console,math]#.init()\n'
CN=['vm_loops','lvm_generic_loops','lvm_instructions','lvm_fast_calls','lvm_tight_loops','lvm_local_calls','lvm_local_ops','lvm_local_call_loops','lvm_slot_hits','lvm_slot_misses','lvm_register_execs','lvm_register_calls','lvm_register_ops']
MODES={'generic':('0','0'),'typed':('1','0'),'optimized':('1','1')}
def program(setup, body, verify):
 initial='\n'.join(f'var b{i}:(int)=rescon.{k}()' for i,k in enumerate(CN))
 measure='\n'.join(f'var e{i}:(int)=rescon.{k}()-b{i}' for i,k in enumerate(CN))
 output='Console.println("RESULT ",elapsed'+''.join(f'," ",e{i}' for i in range(len(CN)))+'," ",rescon.memory_peak())'
 return HEAD+setup+'\n'+initial+'\nvar start:(float)=time.start()\n'+body+'\nvar elapsed:(float)=time.end(start)*1000\n'+measure+'\n'+verify+'\n'+output+'\n'
def run(exe,path,mode):
 vm,local=MODES[mode]; env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM=vm,LUMINO_LVM_LOCAL=local,LUMINO_CLVS='1'); t=time.perf_counter();p=subprocess.run([exe,str(path)],cwd=path.parent,env=env,capture_output=True,text=True,encoding="utf-8",timeout=120)
 if p.returncode:raise RuntimeError(f'{path.name} {mode}: {p.stdout} {p.stderr}')
 result=re.search(r'^RESULT (.+)$',p.stdout,re.M)
 if not result:raise RuntimeError(p.stdout)
 parts=result.group(1).split();vals=dict(zip(CN,map(int,parts[1:-1])));return {'ms':float(parts[0]),'wall_ms':(time.perf_counter()-t)*1000,'rss_bytes':int(parts[-1]),**vals}
def main():
 p=argparse.ArgumentParser();p.add_argument('engine',type=Path);p.add_argument('--samples',type=int,default=5);p.add_argument('--output',type=Path,default=Path('results.json'));p.add_argument('--cases-dir',type=Path);p.add_argument('--probe',action='store_true');p.add_argument('--duel',type=Path);a=p.parse_args();exe=str(a.engine.resolve());out=a.output.resolve();
 try:
  core=min(os.sched_getaffinity(0));os.sched_setaffinity(0,{core});affinity=[core]
 except (AttributeError,OSError):
  affinity=None
  if os.name=='nt':
   import ctypes
   from ctypes import wintypes
   k=ctypes.WinDLL('kernel32',use_last_error=True); k.GetCurrentProcess.restype=wintypes.HANDLE
   k.GetProcessAffinityMask.argtypes=[wintypes.HANDLE,ctypes.POINTER(ctypes.c_size_t),ctypes.POINTER(ctypes.c_size_t)]
   k.SetProcessAffinityMask.argtypes=[wintypes.HANDLE,ctypes.c_size_t]
   h=k.GetCurrentProcess(); pm,sm=ctypes.c_size_t(),ctypes.c_size_t()
   if k.GetProcessAffinityMask(h,ctypes.byref(pm),ctypes.byref(sm)) and pm.value:
    mask=pm.value & -pm.value
    if k.SetProcessAffinityMask(h,mask):affinity=[mask.bit_length()-1]
 results={'engine':subprocess.check_output([exe,'--version'],text=True).strip(),'affinity':affinity,'modes':MODES,'cases':{}}
 with tempfile.TemporaryDirectory() as td:
  td=Path(td)
  for name,(setup,body,verify,n) in cases.items():
   path=td/(name+'.lmno');src=program(setup,body,verify);path.write_text(src,encoding='utf-8');
   if a.cases_dir:a.cases_dir.mkdir(parents=True,exist_ok=True);(a.cases_dir/path.name).write_text(src,encoding='utf-8')
   records={m:[] for m in MODES}
   for m in MODES:records[m].append(run(exe,path,m))
   if not a.probe:
    records={m:[] for m in MODES}
    for i in range(a.samples):
     order=list(MODES);random.Random(260+i).shuffle(order)
     for m in order:records[m].append(run(exe,path,m))
   med={m:statistics.median(r['ms'] for r in rows) for m,rows in records.items()};results['cases'][name]={'n':n,'samples':records,'medians_ms':med};print(f'{name:20} '+ ' '.join(f'{m}={x:8.3f}ms' for m,x in med.items())+f' ratio={med["generic"]/max(med["optimized"],1e-9):.2f}x',flush=True);out.write_text(json.dumps(results,indent=2))
 if a.duel:
  results['duel']={};path=a.duel.resolve()
  for i in range(a.samples):
   order=list(MODES);random.Random(321+i).shuffle(order)
   for mode in order:
    vm,local=MODES[mode];p=subprocess.run([exe,str(path)],cwd=path.parent,env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM=vm,LUMINO_LVM_LOCAL=local),text=True,encoding="utf-8",capture_output=True,timeout=120,check=True);print(mode,p.stdout,flush=True);results['duel'].setdefault(mode,[]).append(p.stdout);out.write_text(json.dumps(results,indent=2))
if __name__=='__main__':main()
