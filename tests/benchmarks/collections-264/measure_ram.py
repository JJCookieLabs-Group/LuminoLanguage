"""Paired RAM peak measurements of unchanged, real integer collection workloads.
Linux wait4 RSS (minimal C launch helper when LUMINO_RAM_PROBE is set);
Windows PROCESS_MEMORY_COUNTERS PeakWorkingSetSize.
All cases have bounded input sizes and independent result checks.
"""
import os, pathlib, random, statistics, subprocess, sys, tempfile, time, json, re
benchroot=pathlib.Path(__file__).parent/'benchmark12'
sys.path.insert(0,str(benchroot))
import benchmark as b
if os.name=='nt':
 import ctypes as c
 from ctypes import wintypes as w
 class Counters(c.Structure):
  _fields_=[('cb',w.DWORD),('PageFaultCount',w.DWORD)]+[(s,c.c_size_t) for s in ('PeakWorkingSetSize','WorkingSetSize','QuotaPeakPagedPoolUsage','QuotaPagedPoolUsage','QuotaPeakNonPagedPoolUsage','QuotaNonPagedPoolUsage','PagefileUsage','PeakPagefileUsage')]
 get_mem=c.windll.psapi.GetProcessMemoryInfo;get_mem.argtypes=[w.HANDLE,c.POINTER(Counters),w.DWORD];get_mem.restype=w.BOOL
base,candidate=map(lambda x:pathlib.Path(x).resolve(),sys.argv[1:3]);dest=pathlib.Path(sys.argv[3]);rng=random.Random(416)
common='addm //Console, multitasks, time//\n#[Console, multitasks, time]#.init()\n'
sources={
'repeat':common+'''var a:(lst)=[7]*1000000
var b:(lst)=[11,-12,13]*150000
assert(a.len()==1000000 AND a[999999]==7 AND b.len()==450000 AND b[449998]==-12)
Console.println(a.len()+b.len()+a[-1]+b[-1])
''',
'concat':common+'''list a:(int)=[]
list b:(int)=[]
for(var i:(int)=0,i<250000,i++):{a.append(i) b.append((i*17)%997)}
var c:(lst)=a+b
assert(c.len()==500000 AND c[249999]==249999 AND c[250000]==0 AND c[-1]==((249999*17)%997))
Console.println(c.len()+c[249999]+c[-1])
''',
'cow_workers':common+'''list data:(int)=[]
for(var i:(int)=0,i<500000,i++):{data.append((i*17)%99991)}
function work(n:(int);return:(int)):{data.append(n) time.sleep(0.15) return data.len()+data[-1]}
list ids:(int)=[]
for(var i:(int)=0,i<8,i++):{var id:(int)=multitasks.thread("work",(i,)) ids.append(id) multitasks.start(id)}
multitasks.joinAll()
var acc:(int)=0
for(id:(int) in ids):{acc+=multitasks.result(id) multitasks.release(id)}
assert(data.len()==500000)
Console.println(acc)
''',
'drain':common+'''list retained:(any)=[]
for(var r:(int)=0,r<8,r++):{
 list data:(int)=[]
 for(var i:(int)=0,i<250000,i++):{data.append((i*17)%997)}
 while(data.len()>0):{data.pop()}
 retained.append(data)
}
assert(retained.len()==8)
var acc:(int)=0
for(data:(any) in retained):{acc+=data.len()}
Console.println(acc)
'''}
want={'repeat':1450020,'concat':749999+(249999*17)%997,'cow_workers':8*500001+sum(range(8)),'drain':0}

def run(exe,source,vm,local,data=b''):
 env=dict(os.environ,LUMINO_VM=vm,LUMINO_LVM_LOCAL=local,LUMINO_CLVS='1',LUMINO_LEGACY='0',LUMINO_MULTITASKS_POOL_SIZE='8')
 start=time.perf_counter();peak=0
 with tempfile.TemporaryFile() as stdout,tempfile.TemporaryFile() as stderr,tempfile.TemporaryFile() as stdin:
  stdin.write(data);stdin.seek(0)
  probe=env.get('LUMINO_RAM_PROBE') if os.name!='nt' else None
  command=[str(exe),str(source)];command=[probe,*command] if probe else command
  p=subprocess.Popen(command,env=env,stdin=stdin,stdout=stdout,stderr=stderr,start_new_session=bool(probe))
  if os.name=='nt':
   while True:
    m=Counters();m.cb=c.sizeof(m)
    if get_mem(int(p._handle),c.byref(m),m.cb):peak=max(peak,m.PeakWorkingSetSize)
    if p.poll() is not None:break
    if time.perf_counter()-start>120:p.kill();p.wait();raise RuntimeError('timeout')
    time.sleep(.002)
  else:
   while True:
    pid,status,rusage=os.wait4(p.pid,os.WNOHANG)
    if pid:p.returncode=os.waitstatus_to_exitcode(status);peak=rusage.ru_maxrss*1024;break
    if time.perf_counter()-start>120:
     if probe:os.killpg(p.pid,9)
     else:p.kill()
     p.wait();raise RuntimeError('timeout')
    time.sleep(.002)
  stdout.seek(0);stderr.seek(0);out=stdout.read().decode().strip();err=stderr.read().decode(errors='replace')
  if probe:
   m=re.search(r'^RAM_PEAK_KIB=(\d+)$',err,re.MULTILINE);assert m,err;peak=int(m.group(1))*1024
  assert p.returncode==0 and peak>0,(source,p.returncode,err,peak)
 return out,peak/1024**2,(time.perf_counter()-start)*1000

report={}
with tempfile.TemporaryDirectory() as d:
 for name,src in sources.items():(pathlib.Path(d)/(name+'.lmno')).write_text(src,encoding='utf-8')
 for label,vm,local in [('OVM','1','1'),('GVM','0','1'),('TVM','1','0')]:
  cases={};report[label]=cases
  for name in sources:
   samples={'base':[],'candidate':[]};source=pathlib.Path(d)/(name+'.lmno')
   for _ in range(3):
    order=[('base',base),('candidate',candidate)];rng.shuffle(order)
    for key,exe in order:
     value,ram,ms=run(exe,source,vm,local)
     assert int(value)==want[name],(label,key,name,value,want[name]);samples[key].append({'mib':ram,'ms':ms})
   med={k: {field:statistics.median(x[field] for x in v) for field in ('mib','ms')} for k,v in samples.items()}
   cases[name]={'median':med,'samples':samples}
   print(label,name,med,flush=True)
  samples={'base':[],'candidate':[]};seed=12345;expected={f.__name__:f(seed,1) for f in b.TASKS}
  for _ in range(3):
   order=[('base',base),('candidate',candidate)];rng.shuffle(order)
   for key,exe in order:
    out,ram,ms=run(exe,benchroot/'benchmark.lmno',vm,local,f'{seed}\n1\n'.encode())
    found={line.split('|')[0]:int(line.split('|')[1]) for line in out.splitlines()}
    assert found==expected,(label,key,found,expected)
    samples[key].append({'mib':ram,'ms':ms})
  med={k: {field:statistics.median(x[field] for x in v) for field in ('mib','ms')} for k,v in samples.items()}
  cases['benchmark12']={'median':med,'samples':samples}
  print(label,'benchmark12',med,flush=True)
dest.write_text(json.dumps(report,indent=2))
