#!/usr/bin/env python3
"""Compare typed/local numeric dispatch and nonescaping list order statistics."""
import os,sys,subprocess,re,statistics as st,random,json,tempfile
from pathlib import Path
bins=[Path(a).resolve() for a in sys.argv[1:3]]
out=Path(sys.argv[3])
try:os.sched_setaffinity(0,{min(os.sched_getaffinity(0))})
except (AttributeError,OSError):pass
HEAD='addm //Console,time,rescon//\n#[Console,time,rescon]#.init()\n'
cases={}
def add(name,setup,body,expected):
 cases[name]=HEAD+setup+'\nvar t0:(float)=time.start()\n'+body+'\nvar ms:(float)=time.end(t0)*1000\n'+f'assert(result=={expected})\nConsole.println("RESULT ",result," ",ms," ",rescon.vm_loops()," ",rescon.lvm_local_calls())\n'
for n in [100,1000,10000,100000]:
 val=0
 for i in range(n):
    if i%2==0 and i%3!=0:val+=i
    elif i%7==0:val-=i
    else:val+=1
 add(f'branch_{n}','''function numeric(n:(int);return:(int)):{
 var s:(int)=0
 for(var i:(int)=0,i<n,i++):{
  if(i%2==0 AND i%3!=0):{s+=i}
  else(if(i%7==0)):{s-=i}
  else():{s++}
 }
 return s
}''',f'var result:(int)=numeric({n})',val)
for n in [1000,40000]:
 val=1
 for i in range(n):
  if i%3==0:val=(val*17+i)%1000003
  else:val=(val*3+i)%1000003
 add(f'recurrence_{n}','''function recurrence(n:(int);return:(int)):{
 var v:(int)=1
 for(var i:(int)=0,i<n,i++):{
  if(i%3==0):{v=(v*17+i)%1000003}
  else():{v=(v*3+i)%1000003}
 }
 return v
}''',f'var result:(int)=recurrence({n})',val)
rng=random.Random(261)
for size,reps in [(15,100000),(128,10000),(1000,1000)]:
 items=[rng.randint(-size*2,size*2) for _ in range(size)];unique=sorted(set(items))
 for rank,expr in [(1,'1'),(-2,'result.len()-2'),(4,'4')]:
  if len(unique)<=abs(rank):continue
  name=f'rank_{size}_{rank}'
  setup='''function unique(list items:(any);return:(lst)):{
 var s:(set)=set(items)
 list out:(any)
 for(x:(any) in s):{out.append(x)}
 return out
}
function rank(list nums:(any);return:(any)):{
 var result:(lst)=unique(nums)
 if(result.len()<5):{return VOID}
 result.sort()
 return result['''+expr+''']
}
list data='''+str(items)
  add(name,setup,f'var result:(any)=VOID\nfor(var i:(int)=0,i<{reps},i++):{{result=rank(data)}}',unique[rank])
def run(exe,path,vm,loc):
 p=subprocess.run([str(exe),str(path)],env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM=vm,LUMINO_LVM_LOCAL=loc,LUMINO_CLVS='1'),capture_output=True,encoding='utf-8',timeout=120)
 if p.returncode:raise RuntimeError((exe,path,p.stdout,p.stderr))
 m=re.search(r'^RESULT (-?\d+) ([\d.eE+-]+) (\d+) (\d+)$',p.stdout,re.M)
 if not m:raise RuntimeError(p.stdout)
 a,b,c,d=m.groups();return dict(result=int(a),ms=float(b),vm_loops=int(c),local_calls=int(d))
records={}
with tempfile.TemporaryDirectory() as td:
 for name,src in cases.items():
  p=Path(td)/(name+'.lmno');p.write_text(src,encoding='utf-8')
  rec={m:[[],[]] for m in ['optimized','typed','generic']}
  modes={'optimized':('1','1'),'typed':('1','0'),'generic':('0','0')}
  for m,(vm,loc) in modes.items():
   # Large rank workloads are expensive in forced Generic; Optimized and typed
   # repeated pair measurements are the focus of this benchmark.
   samples=3 if m=='generic' else 5
   for j in range(samples):
    for k in ([0,1] if j%2==0 else [1,0]):rec[m][k].append(run(bins[k],p,vm,loc))
  records[name]=rec;out.write_text(json.dumps(records,indent=2))
  print(name,{m:[st.median(r['ms'] for r in x) for x in rr] for m,rr in rec.items()},'optimized local calls',[rr[0]['local_calls'] for rr in rec['optimized']],flush=True)
