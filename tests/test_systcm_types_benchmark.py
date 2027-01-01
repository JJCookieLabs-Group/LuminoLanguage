"""Measured typed buffers vs ordinary lists. Normal execution, actual process peak RSS."""
import json,os,statistics,subprocess,sys,tempfile,time
from pathlib import Path
exe=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]);repeats=int(sys.argv[3]) if len(sys.argv)>3 else 5
probe=Path(sys.argv[4]).resolve() if len(sys.argv)>4 and sys.argv[4]!="-" else None
assert probe or os.name=="nt", "POSIX requires native measure_rss probe"
rows=[]
with tempfile.TemporaryDirectory() as td:
    root=Path(td)
    for t,n,expression,expected in [('uint8',500000,'i%256',sum(i%256 for i in range(500000))),('uint64',100000,'9223372036854775808+i',100000*9223372036854775808+99999*100000//2)]:
        common='addm //Console,systcm,time,rescon//\n#[Console,systcm,time,rescon]#.init()\nvar start:(float)=time.start()\n'
        for kind in ('typed-buffer','list'):
            if kind=='typed-buffer':
                declaration=f'var data:(systcm.ptr(systcm.{t}))=systcm.alloc(systcm.{t},{n})';write=f'data[i]={expression}';suffix='systcm.free(data)';expected_bytes=n*(1 if t=='uint8' else 8);bytes_expr='systcm.memSize(data)'
            else:
                declaration='list data:(int)=[]';write=f'data.append({expression})';suffix='';expected_bytes=0;bytes_expr='0'
            p=root/f'{t}-{kind}.lmno'
            p.write_text(common+f'{declaration}\nfor(var i:(int)=0,i<{n},i++):{{{write}}}\nvar sum:(int)=0\nfor(var i:(int)=0,i<{n},i++):{{sum+=data[i]}}\nConsole.println(sum,":",{bytes_expr},":",time.end(start)*1000,":",rescon.memory_peak())\n{suffix}\n',encoding='utf-8')
            for vm,vmflag,local in [('OptVM','1','1'),('GenVM','0','0'),('TypVM','1','0')]:
                env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM=vmflag,LUMINO_LVM_LOCAL=local)
                for i in range(repeats+1):
                    start=time.perf_counter();q=subprocess.run(([str(probe)] if probe else [])+[str(exe),str(p)],env=env,capture_output=True,encoding='utf-8',errors='replace',timeout=120);wall=(time.perf_counter()-start)*1000
                    values=q.stdout.strip().split(':');assert q.returncode==0 and len(values)==4 and values[:2]==[str(expected),str(expected_bytes)],(vm,t,kind,q.stdout,q.stderr)
                    peak=int(q.stderr.strip())/1024 if probe else int(values[3])/1024**2
                    assert peak>0
                    if i:rows.append(dict(vm=vm,type=t,representation=kind,items=n,typed_payload_bytes=expected_bytes,wall_ms=wall,execution_ms=float(values[2]),peak_mib=peak))
                group=[r for r in rows if r['type']==t and r['representation']==kind and r['vm']==vm]
                print(t,kind,vm,'median',round(statistics.median(r['execution_ms'] for r in group),3),'ms',round(statistics.median(r['peak_mib'] for r in group),3),'MiB',flush=True)
out.write_text(json.dumps({'notes':'Normal execution; POSIX native wait4 RSS probe, Windows process peak working set. Internal execution time includes allocation and loops. Typed payload excludes VM overhead. Identical values and verified sums.','platform':sys.platform,'measurements':rows},indent=2))
print('TYPED_BUFFER_BENCHMARK_OK',len(rows))
