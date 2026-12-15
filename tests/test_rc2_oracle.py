"""Independent deterministic RC2 oracle. No benchmark-specific logic."""
import os,random,subprocess,sys,tempfile
from pathlib import Path
exe=Path(sys.argv[1]).resolve();rng=random.Random(250002)
lines=['addm //lumlan//','lumlan.init()'];count=0
def check(expr):
 global count
 lines.append('assert('+expr+')');count+=1
for j in range(80):
 start=rng.randrange(0,20); bound=rng.randrange(start,100); decrement=rng.randrange(0,4); factor=rng.randrange(-50,51); add=rng.randrange(-50,51); acc=rng.choice([rng.randrange(-1000,1000),2**63-2,-2**63+1,2**80]); name=f'v{j}'; limit=f'b{j}'
 lines.extend([f'var {name}:(int)={acc}',f'var {limit}:(int)={bound}',f'for(i:(int)={start},i<{limit},i++):{{var k:(int)=i*({factor}) k+=({add}) {name}+=k {limit}-={decrement}}}'])
 i=start
 while i<bound:
  acc+=i*factor+add;bound-=decrement;i+=1
 check(f'{name}=={acc}');check(f'{limit}=={bound}')
 n=rng.randrange(1,30); acc=0
 lines.extend([f'var nest{j}:(int)=0',f'for(i:(int)=0,i<{n},i++):{{for(k:(int)=0,k<i,k++):{{var t:(int)=i*3+k t+=1 nest{j}+=t}}}}'])
 check(f'nest{j}=={sum(i*3+k+1 for i in range(n) for k in range(i))}')
 a=rng.choice(['abc','def','中文','']);b=rng.choice(['abc','def','中文','']);n=rng.randrange(0,40)
 lines.extend([f'var str{j}:(string)="{a}"',f'var other{j}:(string)="{b}"',f'var sc{j}:(int)=0',f'for(i:(int)=0,i<{n},i++):{{if(str{j}==other{j}):{{sc{j}+=3}}else():{{sc{j}-=2}}}}'])
 expected=(3 if a==b else -2)*n;check(f'sc{j}=={expected}')
 lines.append(f'for(i:(int)=0,i<5,i++):{{if(str{j}==other{j}):{{sc{j}++}} str{j}=other{j}}}')
 check(f'sc{j}=={expected+4+int(a==b)}')
 n=rng.randrange(15,100);lines.extend([f'var d{j}:(dct)={{}}',f'for(i:(int)=0,i<{n},i++):{{d{j}[i]=i*3}}',f'd{j}[-3]=7',f'd{j}[{n+3}]=13'])
 check(f'd{j}[{n-1}]=={(n-1)*3}');check(f'd{j}[-3]==7');check(f'd{j}[{n+3}]==13');check(f'd{j}.len()=={n+2}')
 # Short recursive function with a non-Fibonacci recurrence; local condition/branch fusion.
 n=rng.randrange(1,35);name=f'rs{j}';lines.append(f'lumlan.defin("{name}",(x:(int)),int):{{if(x<=0):{{return 0}} return x+function("{name}",(x-1,))}}');check(f'function("{name}",({n},))=={n*(n+1)//2}')
lines.append('lumlan.cprint("RC2 independent oracle OK\\n")')
with tempfile.TemporaryDirectory() as td:
 p=Path(td)/'rc2.lmno';p.write_text('\n'.join(lines)+'\n',encoding='utf-8')
 for vm,clvs in [('1','1'),('0','1'),('0','0')]:
  env=dict(os.environ,LUMINO_VM=vm,LUMINO_CLVS=clvs);env.pop('LUMINO_HOME',None)
  r=subprocess.run([exe,p],env=env,capture_output=True,text=True,timeout=60)
  print(vm,clvs,r.returncode,r.stdout,r.stderr,flush=True)
  assert r.returncode==0 and r.stdout.strip()=='RC2 independent oracle OK'
print(f'PASS: {count*3} oracle assertions, {count} in each mode')
