#!/usr/bin/env python3
"""Paired baseline/candidate measurements of 2.6.1 development. Full output equality and microbenchmark oracles."""
import argparse,json,os,random,re,statistics as st,subprocess,tempfile
from pathlib import Path
import generic260_matrix as bench

def main():
 p=argparse.ArgumentParser();p.add_argument('baseline',type=Path);p.add_argument('candidate',type=Path);p.add_argument('output',type=Path);p.add_argument('--samples',type=int,default=5);a=p.parse_args()
 bins={n:str(v.resolve()) for n,v in [('baseline',a.baseline),('candidate',a.candidate)]};out=a.output.resolve();out.mkdir(parents=True,exist_ok=True);modes=bench.MODES
 try:os.sched_setaffinity(0,{min(os.sched_getaffinity(0))})
 except (AttributeError,OSError):
  if os.name=='nt':
   import ctypes
   from ctypes import wintypes
   k=ctypes.WinDLL('kernel32',use_last_error=True);k.GetCurrentProcess.restype=wintypes.HANDLE
   k.GetProcessAffinityMask.argtypes=[wintypes.HANDLE,ctypes.POINTER(ctypes.c_size_t),ctypes.POINTER(ctypes.c_size_t)]
   k.SetProcessAffinityMask.argtypes=[wintypes.HANDLE,ctypes.c_size_t]
   h=k.GetCurrentProcess(); pm,sm=ctypes.c_size_t(),ctypes.c_size_t()
   if k.GetProcessAffinityMask(h,ctypes.byref(pm),ctypes.byref(sm)) and pm.value:k.SetProcessAffinityMask(h,pm.value&-pm.value)
 results={};file=out/'micro-results.json'
 def order(i):
  rows=[(m,v) for m in modes for v in bins];random.Random(261+i).shuffle(rows);return rows
 with tempfile.TemporaryDirectory() as td:
  for name,(setup,body,verify,n) in bench.cases.items():
   path=Path(td)/(name+'.lmno');path.write_text(bench.program(setup,body,verify),encoding='utf-8');records={m:{v:[] for v in bins} for m in modes}
   for m,v in order(-1):bench.run(bins[v],path,m)
   for i in range(a.samples):
    for m,v in order(i): records[m][v].append(bench.run(bins[v],path,m))
   results[name]=records;file.write_text(json.dumps(results,indent=2));print(name, ' '.join(f'{m}: {st.median(x["ms"] for x in records[m]["baseline"]):.3f} -> {st.median(x["ms"] for x in records[m]["candidate"]):.3f} ms' for m in modes),flush=True)
 path=Path(__file__).with_name('duel260.lmno').resolve();duel={m:{v:[] for v in bins} for m in modes};file=out/'duel-results.json';reference=None
 for i in range(a.samples):
  for m,v in order(i+100):
   vm,local=modes[m];r=subprocess.run([bins[v],str(path)],env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM=vm,LUMINO_LVM_LOCAL=local,LUMINO_CLVS='1'),capture_output=True,encoding='utf-8',timeout=150,check=True)
   rows=[l.split('| temps =')[0].strip() for l in r.stdout.splitlines() if '| temps =' in l];assert len(rows)==6,r.stdout
   if reference is None:reference=rows
   assert rows==reference,(m,v,rows,reference)
   ms=float(re.search(r'Temps total\s+\|\s*([\d.]+)',r.stdout)[1]);duel[m][v].append({'ms':ms,'log':r.stdout});file.write_text(json.dumps(duel,indent=2));print(f'{i+1} {m} {v}: {ms:.2f}ms',flush=True)
 print('DUEL_GENERIC261_OK all six results identical; 22 microbenchmarks checked in all modes')
 for m,variants in duel.items():
  for v,samples in variants.items():
   times=[x['ms'] for x in samples];print(m,v,'median/min/max',st.median(times),min(times),max(times))
 if os.name!='nt':
  # Allocation measurement separate: glibc probe can be run locally, not used as a timer.
  pass
if __name__=='__main__':main()
