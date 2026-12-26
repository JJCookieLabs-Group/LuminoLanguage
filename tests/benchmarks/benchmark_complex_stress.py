#!/usr/bin/env python3
"""High-scale VM integration with task snapshots, COW and cancellation."""
import os,subprocess,re,json,sys,tempfile,statistics as st
from pathlib import Path
root=Path(__file__).resolve().parents[2]
exe=Path(sys.argv[1]).resolve();out_path=Path(sys.argv[2]) if len(sys.argv)>2 else root/'complex-stress-results.json'
modes={'generic':('0','0','1'),'typed':('1','0','1'),'optimized':('1','1','1'),'generic_unpacked':('0','0','0'),'optimized_unpacked':('1','1','0')}
cases=[('lvm_general.lmno',4),('full_lvm.lmno',4),('lvm_loop_control.lmno',4),('lvm_local.lmno',4),('multitasks_pool_channels.lmno',2),('multitasks_cancellation.lmno',1),('multitasks.lmno',4)]
result={}
def run(path,mode,pool=4):
 vm,loc,clvs=modes[mode]
 env=dict(os.environ,LUMINO_LEGACY='1' if path.name in ('full_lvm.lmno','lvm_loop_control.lmno') else '0',LUMINO_VM=vm,LUMINO_LVM_LOCAL=loc,LUMINO_CLVS=clvs,LUMINO_MULTITASKS_POOL_SIZE=str(pool))
 p=subprocess.run([str(exe),str(path)],env=env,capture_output=True,encoding='utf-8',timeout=120,cwd=path.parent)
 if p.returncode:raise RuntimeError(f'{path.name} {mode}: {p.stdout} {p.stderr}')
 return p.stdout
for filename,pool in cases:
 p=root/'tests/native'/filename
 entries={}
 for mode in modes:
  entries[mode]=run(p,mode,pool);print(filename,mode,'PASS',flush=True)
 result[filename]=entries;out_path.write_text(json.dumps(result,indent=2))
with tempfile.TemporaryDirectory() as td:
 for mode,(vm,local,clvs) in modes.items():
  n=200000 if clvs=='1' else 5000
  expected=n*(n-1)//2
  code=f'''addm //Console,multitasks,time,rescon//
#[Console,multitasks,time,rescon]#.init()
list data:(int)=[]
for(var i:(int)=0,i<{n},i++):{{data.append(i)}}
function worker(k:(int);return:(lst)):{{
    assert(multitasks.current()>0)
    data[0]=k+1
    var total:(int)=0
    for(v:(int) in data):{{total+=v}}
    return [k,total,data[0],data[data.len()-1]]
}}
var t0:(float)=time.start()
list tasks=[]
for(var k:(int)=0,k<8,k++):{{
 var t:(int)=multitasks.thread(worker,(k,))
 tasks.append(t)
 multitasks.start(t)
}}
multitasks.joinAll()
for(var k:(int)=0,k<8,k++):{{
 var r:(lst)=multitasks.result(tasks[k])
 assert(r==[k,{expected}+k+1,k+1,{n-1}])
 multitasks.release(tasks[k])
}}
assert(data[0]==0 AND data[data.len()-1]=={n-1} AND data.len()=={n})
Console.println("STRESS_OK", " ",time.end(t0)*1000," ",rescon.memory_peak())
'''
  p=Path(td)/'cow_stress.lmno';p.write_text(code,encoding='utf-8')
  logs=[]
  for _ in range(3):
   stdout=run(p,mode,8)
   m=re.search(r'STRESS_OK ([\d.eE+-]+) (\d+)',stdout);assert m,stdout
   logs.append({'ms':float(m.group(1)),'peak_bytes':int(m.group(2))})
  result['COW_'+mode]={'elements':n,'workers':8,'samples':logs}
  out_path.write_text(json.dumps(result,indent=2));print('COW',mode,n,'elements',round(st.median(x['ms'] for x in logs),2),'ms',round(st.median(x['peak_bytes'] for x in logs)/1048576,2),'MiB',flush=True)
print('STRESS_ALL_OK',len(cases)*len(modes)+3*len(modes),'runs')
