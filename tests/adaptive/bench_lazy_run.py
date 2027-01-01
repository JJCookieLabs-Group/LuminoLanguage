"""Reproducible launch benchmark with 5000 declared functions, only one called."""
import os,subprocess,tempfile,time,statistics,sys
from pathlib import Path
engine=Path(sys.argv[1]).resolve();probe=Path(sys.argv[2]).resolve()
with tempfile.TemporaryDirectory() as td:
    d=Path(td); p=d/'many.lmno'; p.write_text('from #Console# use {println(42)}\n'+''.join(
        f'function f{i}(x:(int);return:(int)):{{return x+{i}}}\n' for i in range(5000))+'from #Console# use {println(f4999(1))}\n')
    env=dict(os.environ,LUMINO_CACHE_DIR=str(d/'cache'))
    def run(*opts):
        t=time.perf_counter();r=subprocess.run([str(probe),str(engine),str(p),*opts],env=env,capture_output=True,timeout=30)
        assert r.returncode==0 and r.stdout.split()==[b'42',b'5000'],(r.returncode,r.stdout,r.stderr)
        return (time.perf_counter()-t)*1000,int(r.stderr.strip())/1024
    cold=run('--lazy-run','--cached-run')
    modes=[('normal',[]),('lazy',['--lazy-run']),('lazy-cache-warm',['--lazy-run','--cached-run'])]
    samples={label:[] for label,_ in modes}
    for _ in range(7):
        for label,flags in modes:samples[label].append(run(*flags))
    print('5000 functions and exactly one called, source bytes',p.stat().st_size)
    print('lazy cache first launch ms/MiB',cold)
    for label,rows in samples.items():print(label,round(statistics.median(r[0] for r in rows),3),round(statistics.median(r[1] for r in rows),3))
