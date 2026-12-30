"""Packed-list operators preserve alias isolation and integer semantics."""
import os, random, subprocess, sys, tempfile
from pathlib import Path
exe=Path(sys.argv[1]).resolve(); ref=Path(sys.argv[2]).resolve() if len(sys.argv)>2 else exe
rng=random.Random(310241)
source=['addm //Console//','Console.init()']
# Results are checked against independent Python-generated values. Test COW
# isolation for repetition (including 1) and concatenation with empty lists.
for typ in ('int','any'):
 for i in range(24):
    n=rng.randrange(0,12); m=rng.randrange(0,12); count=rng.randrange(-2,9)
    palette=[rng.randrange(-999,999),-2**63,2**63-1,2**40,-2**40]
    a=[rng.choice(palette) for _ in range(n)]; b=[rng.choice(palette) for _ in range(m)]
    if i%4==0:a=[-3+j*5 for j in range(n)];b=[-3+(n+j)*5 for j in range(m)]
    if i%4==1:a=[42]*n;b=[42]*m
    tag=f'{typ}{i}'
    source.extend([f'list a{tag}:({typ})={a}',f'list b{tag}:({typ})={b}',f'var concat{tag}:(lst)=a{tag}+b{tag}',f'var repeat{tag}:(lst)=a{tag}*({count})',f'assert(concat{tag}=={a+b})',f'assert(repeat{tag}=={a*max(0,count)})'])
    if a+b:source.extend([f'concat{tag}[0]=100000007',f'assert(a{tag}=={a} AND b{tag}=={b})'])
    if a*max(0,count):source.extend([f'repeat{tag}[0]=100000009',f'assert(a{tag}=={a})'])
    source.extend([f'a{tag}.append(789)',f'assert(a{tag}.len()=={len(a)+1})'])
# Large COW appends cover the direct native vector path (with capacity headroom),
# the promotion path, and empty-vector reclamation without disturbing snapshots.
source+=['list long:(int)=[]','for(var i:(int)=0,i<40000,i++):{long.append((i*17)%997)}','var copylong:(lst)=long.copy()','copylong.append(123456)','assert(long.len()==40000 AND copylong.len()==40001 AND copylong[-1]==123456)','var wide:(lst)=long.copy()','wide.append(9223372036854775807)','assert(wide[-1]==9223372036854775807 AND long[-1]==((39999*17)%997))','while(copylong.len()>0):{copylong.pop()}','assert(copylong.len()==0 AND long.len()==40000)','copylong.append(7)','assert(copylong[0]==7)','Console.println("RAM_PACKED_OK")']
# Mixed/mutable list operator semantics must use the existing general path.
source+=['var nested:(lst)=[[5]]','var joined:(lst)=nested+nested','joined[0].append(6)','assert(joined[1]==[5,6] AND nested[0]==[5,6])','var repeated:(lst)=nested*2','repeated[1].append(7)','assert(repeated[0]==[5,6,7] AND nested[0]==[5,6,7])']
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'packed.lmno';p.write_text('\n'.join(source),encoding='utf-8')
 for vm,local,clvs in [('1','1','1'),('0','1','1'),('1','0','1'),('0','0','0')]:
  env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM=vm,LUMINO_LVM_LOCAL=local,LUMINO_CLVS=clvs)
  for engine in dict.fromkeys((ref,exe)):
   run=subprocess.run([str(engine),str(p)],env=env,text=True,capture_output=True,timeout=120)
   assert run.returncode==0 and run.stdout=='RAM_PACKED_OK\n',(engine,vm,local,clvs,run.stdout,run.stderr)
 print('RAM_PACKED_OK: 48 randomized operator/alias cases x4 VM modes; shared append, promotion, drain, mixed aliases')
