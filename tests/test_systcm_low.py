"""Portable C-like memory and owned asynchronous-process integration tests."""
import json, os, subprocess, sys, tempfile
from pathlib import Path
exe=Path(sys.argv[1]).resolve()
py=json.dumps(sys.executable,ensure_ascii=False)
def lit(s):return json.dumps(s,ensure_ascii=False)
def spawn(code,ms=5000):return f"systcm.spawn({py},[\"-c\",{lit(code)}],{ms})"
cases={
 "integers-endian":'''
var p:(int)=systcm.malloc(24)
assert(systcm.memSize(p)==24)
systcm.store32(p,305419896)
assert(systcm.load8(p)==120 AND systcm.load16(p)==22136)
assert(systcm.load32(p)==305419896)
var q:(tuple)=systcm.ptrAdd(p,8)
systcm.store64(q,18446744073709551615)
assert(systcm.loadU64(q)==18446744073709551615 AND systcm.loadI64(q)==-1)
systcm.store16(systcm.ptrAdd(p,16),-2)
assert(systcm.loadI16(systcm.ptrAdd(p,16))==-2)
assert(systcm.ptrDiff(q,p)==8)
systcm.free(p)
assert(systcm.memStats()["allocated"]==0)
''',
 "float":'''
var p:(int)=systcm.calloc(4,4)
systcm.storeF32(p,1.25)
systcm.storeF64(systcm.ptrAdd(p,8),-17.5)
assert(systcm.loadF32(p)==1.25 AND systcm.loadF64(systcm.ptrAdd(p,8))==-17.5)
systcm.free(p)
''',
 "bytes-copy-cstring":'''
var p:(int)=systcm.malloc(32)
systcm.writeBytes(p,[1,2,3,4])
systcm.memmove(systcm.ptrAdd(p,1),p,3)
var b:(bytes)=systcm.readBytes(p,4)
assert(b[0]==1 AND b[1]==1 AND b[2]==2 AND b[3]==3)
systcm.memset(systcm.ptrAdd(p,4),255,4)
assert(systcm.load32(systcm.ptrAdd(p,4))==4294967295)
var q:(int)=systcm.malloc(32)
systcm.memcpy(q,p,8)
assert(systcm.load64(q)==systcm.load64(p))
systcm.writeCString(q,"éabc")
assert(systcm.strlen(q)==5 AND systcm.readCString(q)=="éabc")
systcm.writeString(systcm.ptrAdd(q,12),"xyz")
assert(systcm.readString(systcm.ptrAdd(q,12),3)=="xyz")
systcm.free(p)
systcm.free(q)
assert(systcm.memStats()["buffers"]==0)
''',
 "packed-bytes":'''
var p:(int)=systcm.malloc(1048576)
systcm.memset(p,42,1048576)
var b:(bytes)=systcm.readBytes(p,1048576)
assert(b.len()==1048576 AND b[-1]==42)
assert(b.contains(42) AND NOT b.contains(255))
assert(b.find(42)==0 AND b.count(42)==1048576)
assert(b.copy()==b AND b.deepCopy()==b)
assert(b[0:3]==bytes([42,42,42]))
systcm.memset(p,0,1048576)
systcm.writeBytes(p,b)
assert(systcm.load8(p)==42 AND systcm.load8(systcm.ptrAdd(p,1048575))==42)
systcm.free(p)
''',
 "bounds-and-stale":'''
var p:(int)=systcm.malloc(4)
systcm.store32(p,123456)
var endp:(tuple)=systcm.ptrAdd(p,4)
assert(systcm.ptrDiff(endp,p)==4 AND systcm.memSize(endp)==0)
var errors:(int)=0
try:{systcm.load8(endp)}except():{errors++}
try:{systcm.ptrAdd(p,-1)}except():{errors++}
try:{systcm.store8(p,256)}except():{errors++}
try:{systcm.free(systcm.ptrAdd(p,1))}except():{errors++}
var q:(int)=systcm.realloc(p,8)
assert(systcm.load32(q)==123456 AND systcm.load32(systcm.ptrAdd(q,4))==0)
try:{systcm.load8(p)}except():{errors++}
systcm.free(q)
try:{systcm.free(q)}except():{errors++}
try:{systcm.malloc(16777217)}except():{errors++}
try:{systcm.calloc(16777216,2)}except():{errors++}
assert(errors==8)
assert(systcm.memStats()["allocated"]==0)
''',
 "budget":'''
list ptrs:(int)=[]
for(var i:(int)=0,i<4,i++):{ptrs.append(systcm.malloc(16777216))}
assert(systcm.memStats()["allocated"]==67108864)
var caught:(bool)=FALSE
try:{systcm.malloc(1)}except():{caught=TRUE}
assert(caught)
for(p:(int) in ptrs):{systcm.free(p)}
assert(systcm.memStats()["allocated"]==0)
''',
 "async-success":f'''
var j:(int)={spawn("import sys; sys.stdout.write('async'); sys.stderr.write('err'); sys.exit(5)")}
assert(systcm.jobCount()==1)
var r:(dct)=systcm.wait(j)
assert(r["stdout"]=="async" AND r["stderr"]=="err" AND r["code"]==5)
assert(systcm.poll(j)["done"])
assert(NOT systcm.cancel(j))
systcm.release(j)
assert(systcm.jobCount()==0 AND systcm.pid()>0)
''',
 "async-cancel":f'''
var j:(int)={spawn("import time; time.sleep(10)")}
assert(systcm.cancel(j))
var r:(dct)=systcm.wait(j)
assert(r["cancelled"] AND NOT r["timed_out"] AND r["code"]==125)
assert(systcm.poll(j)["state"]=="cancelled")
systcm.release(j)
''',
 "async-error":'''
var j:(int)=systcm.spawn("nonexistent_systcm_123456",[],2000)
var caught:(bool)=FALSE
try:{systcm.wait(j)}except():{caught=TRUE}
assert(caught AND systcm.poll(j)["state"]=="error")
systcm.release(j)
assert(systcm.jobCount()==0)
''',
}
with tempfile.TemporaryDirectory(prefix="systcm low ") as td:
 p=Path(td)/"test.lmno"
 for mode,vm,loc,clvs in [('generic','0','0','1'),('typed','1','0','1'),('optimized','1','1','1'),('typed-unpacked','1','0','0')]:
  for name,src in cases.items():
   p.write_text("addm //systcm,Console//\n#[systcm,Console]#.init()\n"+src+'Console.println("LOW_OK")\n',encoding="utf-8")
   r=subprocess.run([str(exe),str(p)],cwd=td,env={**os.environ,"LUMINO_VM":vm,"LUMINO_LVM_LOCAL":loc,"LUMINO_CLVS":clvs,"PYTHONUTF8":"1"},capture_output=True,encoding="utf-8",timeout=30)
   assert r.returncode==0 and r.stdout.strip()=="LOW_OK",(mode,name,r.stdout,r.stderr)
   print("PASS",mode,name,flush=True)
 print(f"{len(cases)*4}/{len(cases)*4} low-level cases passed")
