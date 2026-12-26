#!/usr/bin/env python3
"""Independent, realistic integration workloads across Generic / Optimized / CLVS."""
import argparse,json,os,random,re,statistics as st,subprocess
from pathlib import Path
cases={}
def add(name,code,expected,extra=''):
 cases[name]=(code,expected,extra)
# 24 x 24 matrices, deterministic oracle independent of Lumino.
n=24
a=[[((i*7+j*3)%17)-8 for j in range(n)] for i in range(n)]
b=[[((i*11+j*5)%19)-9 for j in range(n)] for i in range(n)]
mat=[[sum(a[i][k]*b[k][j] for k in range(n)) for j in range(n)] for i in range(n)]
expected=sum((i+1)*(j+1)*mat[i][j] for i in range(n) for j in range(n))
add('matrix_nested_lists',f'''list a=[]
list b=[]
for(var i:(int)=0,i<{n},i++):{{
 list row_a=[]
 list row_b=[]
 for(var j:(int)=0,j<{n},j++):{{
  row_a.append((i*7+j*3)%17-8)
  row_b.append((i*11+j*5)%19-9)
 }}
 a.append(row_a)
 b.append(row_b)
}}
list output=[]
var checksum:(int)=0
for(var i:(int)=0,i<{n},i++):{{
 list row=[]
 for(var j:(int)=0,j<{n},j++):{{
  var cell:(int)=0
  for(var k:(int)=0,k<{n},k++):{{cell+=a[i][k]*b[k][j]}}
  row.append(cell)
  checksum+=(i+1)*(j+1)*cell
 }}
 output.append(row)
}}
assert(output=={json.dumps(mat,separators=(',',':'))})
''',expected)
n=180
g={i:[(i+1)%n,(i*7+3)%n,(i+17)%n] for i in range(n)}
q=[0];seen={0};head=0;expected=0
while head<len(q):
 v=q[head];head+=1;expected=expected*17+v;expected%=1000003
 for w in g[v]:
  if w not in seen:seen.add(w);q.append(w)
add('graph_bfs_dict_set',f'''dict graph={{}}
for(var i:(int)=0,i<{n},i++):{{graph[i]=[(i+1)%{n},(i*7+3)%{n},(i+17)%{n}]}}
var visited:(set)=set([0])
list queue=[0]
var head:(int)=0
var checksum:(int)=0
while(head<queue.len()):{{
 var node:(int)=queue[head]
 head++
 checksum=(checksum*17+node)%1000003
 for(neighbor:(int) in graph[node]):{{
  if(NOT (neighbor in visited)):{{visited.add(neighbor) queue.append(neighbor)}}
 }}
}}
assert(queue=={q} AND visited.len()=={n})
''',expected)
rng=random.Random(261)
arr=[rng.randint(-9999,9999) for _ in range(512)]
sorted_arr=sorted(arr);expected=sum((i+1)*x for i,x in enumerate(sorted_arr))
add('recursive_merge_sort',f'''function merge_sort(items:(lst);return:(lst)):{{
 if(items.len()<2):{{return items.copy()}}
 var mid:(int)=items.len()/%2
 var left:(lst)=merge_sort(items[:mid])
 var right:(lst)=merge_sort(items[mid:])
 list output=[]
 var i:(int)=0
 var j:(int)=0
 while(i<left.len() AND j<right.len()):{{
  if(left[i]<=right[j]):{{output.append(left[i]) i++}}
  else():{{output.append(right[j]) j++}}
 }}
 while(i<left.len()):{{output.append(left[i]) i++}}
 while(j<right.len()):{{output.append(right[j]) j++}}
 return output
}}
list original={arr}
var sorted_items:(lst)=merge_sort(original)
assert(sorted_items=={sorted_arr} AND original=={arr})
var checksum:(int)=0
for(var k:(int)=0,k<sorted_items.len(),k++):{{checksum+=(k+1)*sorted_items[k]}}
''',expected)
# Fibonacci with recursive memoization and arbitrary precision.
fib=[0,1]
for i in range(2,241):fib.append(fib[-1]+fib[-2])
add('memoized_bigint_recursion','''dict memo={0:0,1:1}
function fib(n:(int);return:(int)):{
 if(n in memo):{return memo[n]}
 var value:(int)=fib(n-1)+fib(n-2)
 memo[n]=value
 return value
}
var checksum:(int)=fib(240)
assert(memo.len()==241)
'''+f'assert(fib(100)=={fib[100]})',fib[240])
# Closures, independent captured state and method alias.
a=b=3;state_a=11;state_b=1000
for i in range(1200):
 if i%2==0:state_a+=i%17;a+=state_a
 else:state_b-=i%13;b+=state_b
expected=a*3+b*7
add('objects_closures_aliases',f'''class Ledger:{{
 var value:(int)=3
 function add(n:(int);return:(VOID)):{{self.value+=n}}
 function get(;return:(int)):{{return self.value}}
}}
function factory(seed:(int);return:(any)):{{var state:(int)=seed function next(n:(int);return:(int)):{{state+=n return state}} return next}}
dynamique a=Ledger()
dynamique b=Ledger()
var x:(any)=factory(11)
var y:(any)=factory(1000)
for(var i:(int)=0,i<1200,i++):{{
 if(i%2==0):{{a.add(x(i%17))}}
 else():{{b.add(y(-(i%13)))}}
}}
assert(a.get()=={a} AND b.get()=={b})
var prior:(int)=a.get()
a.add=b.add
a.add(7)
assert(a.get()==prior AND b.get()=={b+7})
b.add(-7)
rescon.gc_collect()
var checksum:(int)=a.get()*3+b.get()*7
''',expected)
add('nested_copies_cycles','''list child=[1,2]
dict original={"x":[child,child],"y":{"items":[3,4]}}
var shared:(dct)=original.copy()
shared["x"][0].append(99)
assert(original["x"][1]==[1,2,99])
var isolated:(dct)=original.deepCopy()
isolated["x"][0].append(77)
assert(original["x"][0]==[1,2,99])
isolated["y"]["items"][0]=9
assert(original["y"]["items"]==[3,4])
list cycle=[]
cycle.append(cycle)
rescon.gc_collect()
cycle[0].append(123)
assert(cycle.len()==2 AND cycle[1]==123)
cycle.clear()
rescon.gc_collect()
var checksum:(int)=original["x"][0].len()*100+isolated["x"][0].len()*10+isolated["y"]["items"][0]
''',349)
text="Aé中🙂éZ🙂漢 café"*300
counts={}
for ch in text:counts[ch]=counts.get(ch,0)+1
expected=sum(len(k.encode('utf-8'))*v for k,v in counts.items())
# Use byte lengths independent from native character grouping.
add('unicode_histogram',f'''var text:(string)="{text}"
dict counts={{}}
for(c:(char) in text):{{
 if(c in counts):{{counts[c]++}}
 else():{{counts[c]=1}}
}}
assert(counts.len()=={len(counts)} AND text.len()=={len(text)})
'''+''.join(f'assert(counts["{k}"]=={v})\n' for k,v in counts.items())+f'''var checksum:(int)=0
for(k:(string) in counts.keys()):{{
 var raw:(bytes)=k.smanip.encode("utf-8")
 checksum+=raw.len()*counts[k]
}}
''',expected,'smanip')
v=2**180+17
for i in range(220):
 if i%3==0:v=(v<<3)^(i*17)
 elif i%3==1:v=(v>>2)+(2**130)
 else:v=(v*3-i)%((2**211)+12345)
v=(-v)//17
add('bigint_mixed_arithmetic','''var checksum:(int)=2**180+17
for(var i:(int)=0,i<220,i++):{
 if(i%3==0):{checksum=(checksum LSHIFT 3) XOR (i*17)}
 else(if(i%3==1)):{checksum=(checksum RSHIFT 2)+2**130}
 else():{checksum=(checksum*3-i)%(2**211+12345)}
}
checksum=(-checksum)/%17
''',v)
total=0;clean=0
for i in range(500):
 try:
  total+=i%7
  if i%17==0: raise ZeroDivisionError
  total+=100//(i%17)
 except ZeroDivisionError:total-=i%11
 finally:clean+=1
expected=total*1000+clean
add('nested_errors_finally','''var total:(int)=0
var cleaned:(int)=0
function operation(i:(int);return:(int)):{
 return 100/%(i%17)
}
for(var i:(int)=0,i<500,i++):{
 try:{total+=i%7 total+=operation(i)}
 except():{total-=i%11}
 finally:{cleaned++}
}
assert(cleaned==500)
var checksum:(int)=total*1000+cleaned
''',expected)
# Mixed optimized numeric paths and dynamic fallback: prove optimizer executed.
s=0
for i in range(100000):
 if i%2==0 and i%3!=0:s+=i
 elif i%7==0:s-=i
 else:s+=1
add('optimized_and_fallback','''function numeric(n:(int);return:(int)):{
 var s:(int)=0
 for(var i:(int)=0,i<n,i++):{
  if(i%2==0 AND i%3!=0):{s+=i}
  else(if(i%7==0)):{s-=i}
  else():{s++}
 }
 return s
}
list mixed=[1,"x",TRUE,[3,4]]
var alias:(lst)=mixed
alias[3].append(5)
assert(mixed[3]==[3,4,5])
var checksum:(int)=numeric(100000)
''',s)
n=4096
sums=[sum((x+k)%17 for x in range(n)) for k in range(4)]
expected=sum(sums)
add('workers_cow_channels',f'''list data:(int)=[]
for(var i:(int)=0,i<{n},i++):{{data.append(i)}}
function worker(k:(int),cid:(int);return:(int)):{{
 var s:(int)=0
 for(v:(int) in data):{{s+=(v+k)%17}}
 data[0]=k+100
 assert(multitasks.send(cid,[k,s,data[0]],5))
 return s
}}
var cid:(int)=multitasks.channel(8)
list tasks=[]
for(var k:(int)=0,k<4,k++):{{
 var task:(int)=multitasks.thread(worker,(k,cid))
 tasks.append(task)
 multitasks.start(task)
}}
dict received={{}}
var checksum:(int)=0
for(var k:(int)=0,k<4,k++):{{
 var msg:(tuple)=multitasks.receive(cid,5)
 assert(msg[0])
 var packet:(lst)=msg[1]
 received[packet[0]]=packet[1]
 assert(packet[2]==packet[0]+100)
 checksum+=packet[1]
}}
multitasks.joinAll()
for(var k:(int)=0,k<4,k++):{{assert(multitasks.result(tasks[k])==received[k]) multitasks.release(tasks[k])}}
assert(received=={{{','.join(f'{k}:{v}' for k,v in enumerate(sums))}}})
assert(data[0]==0 AND data.len()=={n})
multitasks.close(cid)
multitasks.releaseChannel(cid)
''',expected,'multitasks')
def program(body,expected,extra):
 modules="Console,time,rescon"+(","+extra if extra else "")
 return f'addm //{modules}//\n#[{modules}]#.init()\nvar t0:(float)=time.start()\n'+body+f'\nassert(checksum=={expected})\nvar elapsed:(float)=time.end(t0)*1000\nConsole.println("RESULT ",checksum," ",elapsed," ",rescon.vm_enabled()," ",rescon.vm_loops()," ",rescon.lvm_generic_loops()," ",rescon.lvm_local_calls())\n'
def run(exe,path,vm,loc,clvs,expected,timeout=120):
 env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_VM=vm,LUMINO_LVM_LOCAL=loc,LUMINO_CLVS=clvs,LUMINO_MULTITASKS_POOL_SIZE='4')
 p=subprocess.run([str(exe),str(path)],env=env,capture_output=True,encoding="utf-8",timeout=timeout)
 if p.returncode:raise RuntimeError(f'{exe.name} {path.name} {vm}/{loc}/{clvs}: {p.stdout} {p.stderr}')
 m=re.search(r'^RESULT (-?\d+) ([\d.eE+-]+) (TRUE|FALSE) (\d+) (\d+) (\d+)$',p.stdout,re.M)
 if not m:raise RuntimeError(p.stdout)
 val,ms,flag,opt,gen,calls=m.groups();assert int(val)==expected and (flag=='TRUE')==(vm=='1')
 if vm=='0':assert int(opt)==int(calls)==0
 return dict(result=int(val),ms=float(ms),vm_enabled=flag,optimized_loops=int(opt),generic_loops=int(gen),local_calls=int(calls))
def main():
 ap=argparse.ArgumentParser();ap.add_argument('baseline',type=Path);ap.add_argument('candidate',type=Path);ap.add_argument('--samples',type=int,default=3);ap.add_argument('--out',type=Path,default=Path('complex-vm-results.json'));ap.add_argument('--dir',type=Path,default=Path('complex-vm-cases'));args=ap.parse_args()
 args.dir.mkdir(exist_ok=True,parents=True)
 try:os.sched_setaffinity(0,{min(os.sched_getaffinity(0))})
 except (OSError,AttributeError):
  if os.name=="nt":
   import ctypes
   from ctypes import wintypes
   k=ctypes.WinDLL("kernel32",use_last_error=True)
   k.GetCurrentProcess.restype=wintypes.HANDLE
   k.GetProcessAffinityMask.argtypes=[wintypes.HANDLE,ctypes.POINTER(ctypes.c_size_t),ctypes.POINTER(ctypes.c_size_t)]
   k.SetProcessAffinityMask.argtypes=[wintypes.HANDLE,ctypes.c_size_t]
   process=k.GetCurrentProcess();pm=ctypes.c_size_t();sm=ctypes.c_size_t()
   if k.GetProcessAffinityMask(process,ctypes.byref(pm),ctypes.byref(sm)) and pm.value:
    k.SetProcessAffinityMask(process,pm.value & -pm.value)
 modes={'baseline_generic':(args.baseline.resolve(),'0','0','1'),'candidate_generic':(args.candidate.resolve(),'0','0','1'),'baseline_optimized':(args.baseline.resolve(),'1','1','1'),'candidate_optimized':(args.candidate.resolve(),'1','1','1'),'candidate_typed':(args.candidate.resolve(),'1','0','1'),'candidate_generic_clvs_off':(args.candidate.resolve(),'0','0','0'),'candidate_optimized_clvs_off':(args.candidate.resolve(),'1','1','0')}
 out={}
 for name,(body,expected,extra) in cases.items():
  p=(args.dir/(name+'.lmno')).resolve();p.write_text(program(body,expected,extra),encoding='utf-8')
  rec={m:[] for m in modes}
  for rep in range(args.samples):
   order=list(modes);random.Random(261+rep).shuffle(order)
   for label in order:
    exe,vm,loc,clvs=modes[label];rec[label].append(run(exe,p,vm,loc,clvs,expected))
  out[name]={'expected':expected,'samples':rec,'medians_ms':{m:st.median(r['ms'] for r in rows) for m,rows in rec.items()}}
  args.out.write_text(json.dumps(out,indent=2));print(name,expected,out[name]['medians_ms'],'optimized loops/local calls',rec['candidate_optimized'][0]['optimized_loops'],rec['candidate_optimized'][0]['local_calls'],flush=True)
 assert sum(c['samples']['candidate_optimized'][0]['optimized_loops']+c['samples']['candidate_optimized'][0]['local_calls'] for c in out.values())>0
 print('COMPLEX_VM_OK',len(out),'workloads',len(modes)*args.samples*len(out),'runs',flush=True)
if __name__=="__main__":main()
