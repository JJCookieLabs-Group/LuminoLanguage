"""Deterministic independent oracle for dense transitions and checked fusions."""
import os
import random
import subprocess
import sys
import tempfile
from pathlib import Path

exe = Path(sys.argv[1]).resolve()
rng = random.Random(250004)
lines = ['addm //lumlan//', 'lumlan.init()']
count = 0

def check(expr):
    global count
    lines.append(f'assert({expr})')
    count += 1

for j in range(60):
    n = rng.randrange(1, 150)
    stride, offset, delta = rng.randrange(-25, 26), rng.randrange(-50, 51), rng.randrange(-30, 31)
    times = rng.randrange(0, 3*n+1)
    scale = rng.randrange(-10, 11)
    d, acc = f'd{j}', f'total{j}'
    values = {i: i*scale for i in range(n)}
    start = rng.choice([0, 2**63-2, -2**63+1, 2**80])
    total = start
    lines += [f'var {d}:(dct)={{}}', f'for(i:(int)=0,i<{n},i++):{{{d}[i]=i*({scale})}}',
              f'var {acc}:(int)={start}',
              f'for(i:(int)=0,i<{times},i++):{{var k:(int)=(i*({stride})+({offset}))%{n} {d}[k]={d}[k]+({delta}) {acc}+={d}[k]}}']
    for i in range(times):
        k = (i*stride+offset)%n
        values[k] += delta
        total += values[k]
    check(f'{acc}=={total}')
    check(f'{d}.len()=={n}')
    check(f'{d}[{n-1}]=={values[n-1]}')
    # Force nonsequential dense keys, then sparse and generic storage.
    for k in (n+3, n+1, n-1, n, -1, 1048576):
        value = rng.randrange(-500, 501)
        values[k] = value
        lines.append(f'{d}[{k}]={value}')
        check(f'{d}[{k}]=={value}')
        check(f'{d}.find({k})=={list(values).index(k)}')
    check(f'NOT ({n+2} in {d})')
    check(f'{d}.keys()==[{",".join(map(str,values))}]')
    check(f'{d}.len()=={len(values)}')
    check(f'{d}.del({n+1})=={values[n+1]}')
    check(f'NOT ({n+1} in {d})')

for j in range(120):
    a = rng.choice([rng.randrange(-100,101), 2**63-1, -2**63, 2**62, -2**62])
    b = rng.randrange(-50,51)
    c = rng.choice([i for i in range(-19,20) if i])
    n = rng.randrange(1,40)
    lines += [f'var v{j}:(int)=0', f'var q{j}:(int)={c}',
              f'for(i:(int)=0,i<{n},i++):{{v{j}+=((i+({a}))*({b})+1)%q{j} q{j}+=({1 if c>0 else -1})}}']
    expected = sum(((i+a)*b+1)%(c+(i if c>0 else -i)) for i in range(n))
    check(f'v{j}=={expected}')

lines.append('lumlan.cprint("RC4 independent oracle OK\\n")')
with tempfile.TemporaryDirectory() as td:
    p = Path(td)/'rc4.lmno'
    p.write_text('\n'.join(lines)+'\n', encoding='utf-8')
    for vm, clvs in [('1','1'),('0','1'),('0','0')]:
        env = dict(os.environ, LUMINO_VM=vm, LUMINO_CLVS=clvs)
        env.pop('LUMINO_HOME', None)
        r = subprocess.run([exe,p],env=env,capture_output=True,text=True,timeout=60)
        print(vm,clvs,r.returncode,r.stdout,r.stderr,flush=True)
        assert r.returncode==0 and r.stdout.strip()=='RC4 independent oracle OK'
print(f'PASS: {count*3} oracle assertions, {count} in each mode')
