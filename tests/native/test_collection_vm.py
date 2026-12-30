"""Portable differential and randomized checks for no-JIT collection changes."""
import json, os, random, subprocess, sys, tempfile
from pathlib import Path
engine=Path(sys.argv[1]).resolve(); baseline=Path(sys.argv[2]).resolve() if len(sys.argv)>2 else None
rng=random.Random(27464)
lines=['addm //Console//','Console.init()'];checks=0
def emit(s): lines.append(s)
def ck(expr):
 global checks
 checks+=1;lines.append('assert('+expr+')')
def lst(x):return '['+','.join(str(v) for v in x)+']'
def tup(a,b):return '('+str(a)+','+str(b)+')'
# Dense, nonsequential & sparse dictionary mutations with snapshot and COW.
for c in range(40):
 name=f'd{c}';data={}
 emit(f'dict {name}={{}}')
 seeds=list(range(30)) if c%2==0 else [rng.randrange(-1000,1000)*100003 for _ in range(30)]
 for k in seeds:
  value=rng.randrange(-10000,10000);data[k]=value;emit(f'{name}[{k}]={value}')
 snapshot=list(data.items())
 emit(f'var old{c}:(dct)={name}.copy()')
 emit(f'var keys{c}:(lst)={name}.keys()')
 emit(f'var vals{c}:(lst)={name}.values()')
 emit(f'var items{c}:(lst)={name}.items()')
 for i in range(20):
  op=rng.randrange(4)
  if op==0 and data:
   k=rng.choice(list(data));ck(f'{name}.del({k})=={data.pop(k)}')
  elif op==1:
   k=rng.choice(seeds+[rng.randrange(-1000,1000)]);value=rng.randrange(-9999,9999);data[k]=value;emit(f'{name}[{k}]={value}')
  elif op==2 and data:
   k=rng.choice(list(data));ck(f'{name}[{k}]=={data[k]}')
  else:
   ck(f'{name}.len()=={len(data)}')
  ck(f'{name}.keys()=={lst(list(data))}')
  ck(f'{name}.values()=={lst(list(data.values()))}')
  ck(f'{name}.items()==['+','.join(tup(k,v) for k,v in data.items())+']')
 ck(f'keys{c}=={lst([k for k,v in snapshot])}')
 ck(f'vals{c}=={lst([v for k,v in snapshot])}')
 ck(f'items{c}==['+','.join(tup(k,v) for k,v in snapshot)+']')
 ck(f'old{c}.keys()==keys{c}')
 emit(f'{name}.clear()');ck(f'{name}.len()==0');ck(f'old{c}.len()=={len(snapshot)}')
# Force the expanded local register path, with observable mutation and
# runtime-generated expected outputs. No assertions inside optimized functions.
emit('''function ops(seed:(int);return:(lst)):{
    list a:(int)=[1,2,3,4]
    list copy:(int)=[]
    for(v:(int) in a):{
        copy.append(v)
        a.append(seed+v)
        a[0]=a[0]+1
    }
    var end:(int)=a.pop()
    a[-1]=end
    return [copy,a,end]
}
function dict_walk(seed:(int);return:(lst)):{
    dict d={1:5,3:7,9:11}
    list seen:(int)=[]
    for(k:(int) in d):{
        seen.append(k)
        d[k+100]=seed+k
    }
    var sum:(int)=0
    for(k:(int) in d):{sum+=d[k]}
    return [seen,sum,d]
}
function local_stack(seed:(int),n:(int);return:(int)):{
    list a:(int)=[]
    var x:(int)=seed
    var acc:(int)=0
    for(var i:(int)=0,i<n,i++):{
      x=(x*1664525+1013904223)%2147483647
      if(x%3!=0 OR a.len()==0):{a.append(x%10000)}
      else():{acc+=a.pop()}
    }
    while(a.len()>0):{acc+=a.pop()}
    return acc
}''')
for i in range(100):
 seed=rng.randrange(1,1000000);n=rng.randrange(0,200)
 ck(f'ops({seed})==[[1,2,3,4],'+lst([5,2,3,4,seed+1,seed+2,seed+4])+f',{seed+4}]')
 want=23+3*seed+13
 ck(f'dict_walk({seed})[0]==[1,3,9]')
 ck(f'dict_walk({seed})[1]=={want}')
 x=seed;stack=[];acc=0
 for j in range(n):
  x=(x*1664525+1013904223)%2147483647
  if x%3!=0 or not stack:stack.append(x%10000)
  else:acc+=stack.pop()
 acc+=sum(stack)
 ck(f'local_stack({seed},{n})=={acc}')
emit('Console.println("COLLECTION_VM_OK")')
with tempfile.TemporaryDirectory() as td:
 path=Path(td)/'checks.lmno';path.write_text('\n'.join(lines)+'\n',encoding='utf8')
 for vm,local,clvs in [('1','1','1'),('0','1','1'),('1','0','1'),('0','1','0')]:
  env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM=vm,LUMINO_LVM_LOCAL=local,LUMINO_CLVS=clvs)
  for exe in ([baseline,engine] if baseline else [engine]):
   r=subprocess.run([str(exe),str(path)],env=env,capture_output=True,encoding='utf8',timeout=150)
   assert r.returncode==0 and r.stdout.strip()=='COLLECTION_VM_OK',(exe,vm,local,clvs,r.stdout[-200:],r.stderr[-400:])
  print(vm,local,clvs,checks,'passed',flush=True)
