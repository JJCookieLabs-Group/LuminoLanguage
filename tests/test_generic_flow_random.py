#!/usr/bin/env python3
"""Independent randomized control-flow differential tests for the Generic shadow executor."""
import os,random,subprocess,sys,tempfile
from pathlib import Path
rng=random.Random(2610502)
parts=['addm //Console//\nConsole.init()']
checks=0
for k in range(80):
    lo=rng.randint(-8,3);hi=rng.randint(8,24);step=rng.randint(1,4)
    m=rng.randint(2,9);n=rng.randint(2,8);threshold=rng.randint(3,14);b=rng.randint(0,4)
    acc=rng.randint(-100,100);initial=acc
    for i in range(lo,hi,step):
      for j in range(0,n):
        if (i+j)%m==0 or (j>threshold and i%2==0):continue
        if j==b and i%3==0:break
        if (i*j)%n==0 and not (i<0 and j%2==0):acc=(acc*3+i-j)%1009
        else:acc=(acc+j-i)%1009
    parts.append(f'''var s{k}:(int)={initial}
for(var i:(int)={lo},i<{hi},i+={step}):{{
 for(var j:(int)=0,j<{n},j++):{{
  if ((i+j)%{m}==0 OR (j>{threshold} AND i%2==0)):{{continue}}
  if (j=={b} AND i%3==0):{{break}}
  if ((i*j)%{n}==0 AND NOT (i<0 AND j%2==0)):{{s{k}=(s{k}*3+i-j)%1009}}
  else():{{s{k}=(s{k}+j-i)%1009}}
 }}
}}
assert(s{k}=={acc},"nested randomized {k}")''')
    checks+=1
for k in range(60):
    lo=rng.randint(0,8);hi=rng.randint(10,80);m=rng.randint(2,11);n=rng.randint(2,13);offset=rng.randint(0,8)
    i=lo;acc=offset
    while i<hi:
      i+=1
      if i%m==0:continue
      if i%n==0 and i>hi//2:break
      if i%m!=0 and (100//(i%m))>12:acc+=i%17
      if i%n==0 or 100//(i%n)>10:acc-=i%13
    parts.append(f'''var w{k}:(int)={lo}
var t{k}:(any)={offset}
while(w{k}<{hi}):{{
 w{k}++
 if(w{k}%{m}==0):{{continue}}
 if(w{k}%{n}==0 AND w{k}>{hi//2}):{{break}}
 if(w{k}%{m}!=0 AND 100/%(w{k}%{m})>12):{{t{k}+=w{k}%17}}
 if(w{k}%{n}==0 OR 100/%(w{k}%{n})>10):{{t{k}-=w{k}%13}}
}}
assert(w{k}=={i} AND t{k}=={acc},"while randomized {k}")''')
    checks+=2
for k in range(30):
    start=2**63-rng.randint(1,5);initial=start
    increments=rng.randint(8,15);a=0
    for i in range(increments):
      if i%2==0:start+=3
      else:start-=1
      a+=i
    parts.append(f'''var o{k}:(int)={initial}
var q{k}:(int)=0
for(var i:(int)=0,i<{increments},i++):{{
 if(i%2==0):{{o{k}+=3}}else():{{o{k}--}} q{k}+=i
}}
assert(o{k}=={start} AND q{k}=={a},"overflow randomized {k}")''')
    checks+=2
# Same Runtime executes more function-loop plans than the cache capacity.
# Revisit the first functions after eviction, with independently computed values.
for k in range(40):
    m=k%7+2
    parts.append(f"""function cache{k}(n:(int);return:(int)):{{
    var t:(int)={k}
    for(var i:(int)=0,i<n,i++):{{if(i%{m}==0):{{t+=i}}else():{{t--}}}}
    return t
}}""")
for k in list(range(40))+list(reversed(range(40)))+list(range(10)):
    n=rng.randrange(5,35);m=k%7+2
    expected=k+sum(i if i%m==0 else -1 for i in range(n))
    parts.append(f'assert(cache{k}({n})=={expected},"cache eviction {k}")')
    checks+=1
parts.append('Console.println("RANDOM_GENERIC_FLOW_OK")')
exe=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as td:
 p=Path(td)/'flow.lmno';p.write_text('\n'.join(parts),encoding='utf-8')
 for vm,loc,clvs in [('0','0','1'),('1','0','1'),('1','1','1'),('0','0','0')]:
  r=subprocess.run([str(exe),str(p)],env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM=vm,LUMINO_LVM_LOCAL=loc,LUMINO_CLVS=clvs),capture_output=True,encoding='utf-8',timeout=30)
  assert r.returncode==0 and 'RANDOM_GENERIC_FLOW_OK' in r.stdout,(vm,loc,clvs,r.stdout,r.stderr)
 print(f'{checks} independent randomized assertions passed in all four modes')
