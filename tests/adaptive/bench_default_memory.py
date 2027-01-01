"""Paired default-mode peak-RSS benchmark, no adaptive execution flags."""
from pathlib import Path
import argparse, csv, json, os, statistics, subprocess, sys, tempfile, time
p=argparse.ArgumentParser();p.add_argument('baseline');p.add_argument('candidate');p.add_argument('--probe');p.add_argument('--out',required=True);p.add_argument('--repeats',type=int,default=5);p.add_argument('--minimum-large-reduction',type=float,default=.20);a=p.parse_args();assert 0<=a.minimum_large_reduction<1
base=Path(a.baseline).resolve();engine=Path(a.candidate).resolve();probe=Path(a.probe).resolve() if a.probe else None
if os.name=='nt':
    import ctypes as c
    from ctypes import wintypes as w
    class Counters(c.Structure):
        _fields_=[('cb',w.DWORD),('PageFaultCount',w.DWORD)]+[(s,c.c_size_t) for s in ('PeakWorkingSetSize','WorkingSetSize','QuotaPeakPagedPoolUsage','QuotaPagedPoolUsage','QuotaPeakNonPagedPoolUsage','QuotaNonPagedPoolUsage','PagefileUsage','PeakPagefileUsage')]
    get_mem=c.windll.psapi.GetProcessMemoryInfo;get_mem.argtypes=[w.HANDLE,c.POINTER(Counters),w.DWORD];get_mem.restype=w.BOOL

def run(exe,path,env):
    start=time.perf_counter();cmd=[str(exe),str(path)]
    if probe:
        q=subprocess.run([str(probe),*cmd],env=env,capture_output=True,timeout=90)
        assert q.returncode==0,(cmd,q.stderr,q.stdout)
        return q.stdout.strip(),(time.perf_counter()-start)*1000,int(q.stderr.strip())/1024
    assert os.name=='nt','use the native measure_rss probe on POSIX'
    with tempfile.TemporaryFile() as out,tempfile.TemporaryFile() as err:
        q=subprocess.Popen(cmd,env=env,stdout=out,stderr=err);peak=0
        while True:
            m=Counters();m.cb=c.sizeof(m)
            if get_mem(int(q._handle),c.byref(m),m.cb):peak=max(peak,m.PeakWorkingSetSize)
            if q.poll() is not None:break
            if time.perf_counter()-start>90:q.kill();q.wait();raise RuntimeError('timeout')
            time.sleep(.001)
        out.seek(0);err.seek(0);result=out.read().strip();assert q.returncode==0 and peak>0,(cmd,result,err.read(),peak)
        return result,(time.perf_counter()-start)*1000,peak/1024**2

rows=[]
with tempfile.TemporaryDirectory(prefix='lm-default-memory-') as tmp:
    root=Path(tmp)
    fixtures={
      'startup':('addm //Console,time//\n#[Console,time]#.init()\nConsole.println(42)\ntime.sleep(0.025)\n','42'),
      'large-source':('var x:(int)=0\n'+('x+=1\n'*50000)+'from #Console# use {println(x)}\n','50000'),
      'many-functions':(''.join(f'function f{i}(x:(int);return:(int)):{{return x+{i}}}\n' for i in range(5000))+'from #Console# use {println(f4999(1))}\n','5000'),
      'collections':('''addm //Console//
Console.init()
list a:(int)=[]
dict b={}
for(var i:(int)=0,i<100000,i++):{a.append(i) b[i]=i*2}
var total:(int)=0
for(var i:(int)=0,i<100000,i++):{total+=a[i]+b[i]}
Console.println(total)
''','14999850000'),
      'classes-unicode':('''addm //Console//
Console.init()
class Counter:{var value:(int)=0 function inc(n:(int);return:(VOID)):{self.value+=n} function get(;return:(int)):{return self.value}}
var total:(int)=0
for(var i:(int)=0,i<4000,i++):{dynamique obj=Counter() obj.inc(i) total+=obj.get()}
var text:(string)="é中🌟a"
var count:(int)=0
for(var i:(int)=0,i<4000,i++):{assert(text.len()==4 AND text[1]=='中' AND text[2]=='🌟') for(c:(char) in text):{if(c!='a'):{count++}}}
Console.println(total,":",count)
''','7998000:12000'),
      'workers':('''addm //Console,multitasks//
#[Console,multitasks]#.init()
list data:(int)=[]
for(var i:(int)=0,i<200000,i++):{data.append((i*17)%99991)}
function work(n:(int);return:(int)):{data.append(n) return data.len()+data[-1]}
list ids:(int)=[]
for(var i:(int)=0,i<8,i++):{var id:(int)=multitasks.thread("work",(i,)) ids.append(id) multitasks.start(id)}
multitasks.joinAll()
var total:(int)=0
for(id:(int) in ids):{total+=multitasks.result(id) multitasks.release(id)}
assert(data.len()==200000)
Console.println(total)
''',str(8*200001+sum(range(8))))
    }
    for name,(code,expected) in fixtures.items():
        source=root/(name+'.lmno');source.write_text(code,encoding='utf-8')
        for mode,vm,local in [('OptVM','1','1'),('GenVM','0','0'),('TypVM','1','0')]:
            env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM=vm,LUMINO_LVM_LOCAL=local,LUMINO_MULTITASKS_POOL_SIZE='8')
            for i in range(a.repeats+1):
                order=[('baseline',base),('candidate',engine)]
                if i%2:order.reverse()
                for label,exe in order:
                    result,wall,peak=run(exe,source,env);assert result==expected.encode(),(name,mode,label,result,expected)
                    if i:rows.append(dict(case=name,vm=mode,engine=label,wall_ms=wall,peak_mib=peak))
            grouped={label:[r for r in rows if r['case']==name and r['vm']==mode and r['engine']==label] for label in ('baseline','candidate')}
            print(name,mode,*[(label,round(statistics.median(r['wall_ms'] for r in rs),3),round(statistics.median(r['peak_mib'] for r in rs),3)) for label,rs in grouped.items()],flush=True)
    # Normal mode must not execute a prior statement on any later parse error,
    # even with a source larger than the token-chunk threshold.
    for prefix,suffix in (('', 'var broken:(int)=\n'),('', '@\n'),('from #Console# use {1}\n','var broken:(int)=\n')):
        source=root/'invalid.lmno';source.write_text('from #Console# use {println("BAD")}\n'+prefix+'pass\n'*20000+suffix)
        results=[subprocess.run([str(exe),str(source)],capture_output=True,timeout=30) for exe in (base,engine)]
        assert all(r.returncode!=0 and not r.stdout for r in results),(suffix,results)
        assert results[0].stderr==results[1].stderr,(suffix,results)
Path(a.out).write_text(json.dumps({'platform':sys.platform,'measurements':rows},indent=2))
with Path(a.out).with_suffix('.csv').open('w',newline='') as f:
    w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
print('DEFAULT_MEMORY_ORACLE_OK',len(rows))

# Prove a meaningful default-mode improvement on the large-source fixture.
for vm in ('OptVM','GenVM','TypVM'):
    peak=lambda name: statistics.median(r['peak_mib'] for r in rows if r['case']=='large-source' and r['vm']==vm and r['engine']==name)
    assert peak('candidate') < peak('baseline')*(1-a.minimum_large_reduction),(vm,peak('baseline'),peak('candidate'))
print('DEFAULT_MEMORY_REDUCTION_OK')
