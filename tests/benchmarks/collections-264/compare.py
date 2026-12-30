import os,sys,subprocess,pathlib,random,statistics,json
from pathlib import Path
d=Path(__file__).parent
sys.path.insert(0,str(d/'benchmark12'))
import benchmark as b
def oracle(seed,n):
 M=2147483647; ds={};total=0
 for i in range(n):ds[i]=i+seed
 for i in range(n):
  k=(i*17+seed)%n;ds[k]+=3;total=(total+ds[k])%M
 m={'int_dict':total};ds={'a':0,'b':1,'c':2,'d':3};total=0
 for i in range(n):
  k=(i*17+seed)%1000;ds[k]=ds[k]+1 if k in ds else seed%97;total=(total+ds[k]+ds['a'])%M
 m['mixed_dict']=total;stack=[];x=seed;total=0
 for i in range(n):
  x=b.next_value(x)
  if x%3!=0 or not stack:stack.append(x%10000)
  else:total=(total+stack.pop())%M
 while stack:total=(total+stack.pop())%M
 m['stack_ops']=total;arr=list(range(n));total=0
 for i in range(n):
  k=(i*17+seed)%n;arr[k]+=seed%97;total=(total+arr[k])%M
 m['index_updates']=total;return m
base=Path(sys.argv[1]).resolve(); candidate=Path(sys.argv[2]).resolve(); count=int(sys.argv[4]) if len(sys.argv)>4 else 5
rng=random.Random(38491)
reports={}
for mode,vm,local in (('1','1','1'),('0','0','1'),('typed','1','0')):
 samples={name:[] for name in ('baseline','candidate')}
 for i in range(count+1):
  seed=rng.randrange(1,2147483647)
  expected={f.__name__:f(seed,1) for f in b.TASKS}
  micro=oracle(seed,20000)
  table={i:3*i for i in range(12000)}; s=0
  for j in range(24):
   keys=list(table); vals=list(table.values());s+=keys[0]+keys[-1]+vals[0]+vals[-1]+len(keys)+len(vals);table[j]+=1
  snapshots={'snapshot':s}
  for j in range(1000):s+=table.pop(j*3)
  table[0]=99;s+=list(table)[-1]+table[0]+len(table);snapshots['delete']=s
  # Interleave the same workload before moving to the next one.
  pair_times={'baseline':{},'candidate':{}}
  for src,n,want in [(d/'benchmark12'/'benchmark.lmno',1,expected),(d/'collection-bench.lmno',20000,micro),(d/'dict-snapshots.lmno',12000,snapshots)]:
   order=[('baseline',base),('candidate',candidate)];rng.shuffle(order)
   for name,exe in order:
    env={**os.environ,'LUMINO_VM':vm,'LUMINO_LEGACY':'0','LUMINO_LVM_LOCAL':local,'LUMINO_CLVS':'1'}
    proc=subprocess.run([str(exe),str(src)],input=(f'{n}\n' if src.name=='dict-snapshots.lmno' else f'{seed}\n{n}\n'),text=True,capture_output=True,timeout=60,check=True,env=env)
    got={}
    for l in proc.stdout.splitlines():
     k,v,t=l.split('|');got[k]=int(v);pair_times[name][k]=float(t)
    assert got==want,(name,mode,seed,got,want)
  if i:
   for name,times in pair_times.items():samples[name].append(times)
  print('mode',mode,'run',i,flush=True)
 medians={k:{task:statistics.median(s[task] for s in rows) for task in rows[0]} for k,rows in samples.items()}
 totals={k:statistics.median(sum(x[f.__name__] for f in b.TASKS) for x in rows) for k,rows in samples.items()}
 reports[mode]={'medians':medians,'total_12':totals,'samples':samples}
 print(mode, json.dumps({'medians':medians,'total_12':totals}),flush=True)
Path(sys.argv[3]).write_text(json.dumps(reports,indent=2))
