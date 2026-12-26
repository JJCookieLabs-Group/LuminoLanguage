"""Portable integration: OS randomness, atomic replacement, interprocess locks."""
from pathlib import Path
import json, os, subprocess, sys, tempfile
engine=Path(sys.argv[1]).resolve()
def lit(s):return json.dumps(str(s),ensure_ascii=False)
with tempfile.TemporaryDirectory(prefix="systcm util ") as td:
 d=Path(td)
 file=d/"data é.bin"; lock=d/"test.lock"; child=d/"lock-child.lmno"; script=d/"test.lmno"
 child.write_text(f'''addm //systcm,Console//
#[systcm,Console]#.init()
var l:(any)=systcm.lockFile({lit(lock)},100)
if(l==VOID):{{Console.println("BUSY")}}else():{{systcm.unlockFile(l) Console.println("FREE")}}
''',encoding="utf-8")
 cases={
  "secure-random":'''
var b:(bytes)=systcm.secureBytes(32)
assert(b.len()==32)
var a:(string)=systcm.secureHex(32)
var c:(string)=systcm.secureHex(32)
assert(a.len()==64 AND c.len()==64 AND a!=c)
var id:(string)=systcm.uuid4()
assert(id.len()==36 AND id[14]=="4" AND id[19] in "89ab")
assert(systcm.secureInt(-9,-9)==-9)
for(var i:(int)=0,i<100,i++):{
    var n:(int)=systcm.secureInt(-15,73)
    assert(n>=-15 AND n<=73)
}
var wide:(int)=systcm.secureInt(-9223372036854775808,9223372036854775807)
assert(wide>=-9223372036854775808 AND wide<=9223372036854775807)
var caught:(bool)=FALSE
try:{systcm.secureInt(3,2)}except():{caught=TRUE}
assert(caught)
''',
  "atomic-write":f'''
var r:(dct)=systcm.atomicWrite({lit(file)},"hello")
assert(r["committed"] AND r["bytes"]==5)
r=systcm.atomicWrite({lit(file)},[0,255,1,2])
assert(r["committed"] AND r["bytes"]==4)
systcm.syncFile({lit(file)})
var caught:(bool)=FALSE
try:{{systcm.atomicWrite({lit(d)},"should not overwrite directory")}}except():{{caught=TRUE}}
assert(caught)
''',
  "process-lock":f'''
var l:(any)=systcm.lockFile({lit(lock)},1000)
assert(l!=VOID AND systcm.lockCount()==1)
assert(systcm.lockFile({lit(lock)},5)==VOID)
var r:(dct)=systcm.exec({lit(engine)},[{lit(child)}],5000)
assert(r["code"]==0 AND "BUSY" in r["stdout"])
systcm.unlockFile(l)
assert(systcm.lockCount()==0)
r=systcm.exec({lit(engine)},[{lit(child)}],5000)
assert(r["code"]==0 AND "FREE" in r["stdout"])
var caught:(bool)=FALSE
try:{{systcm.unlockFile(l)}}except():{{caught=TRUE}}
assert(caught)
''',
  "which":f'''
assert(systcm.which({lit(sys.executable)})!=VOID)
assert(systcm.which({lit("cmd" if os.name=="nt" else "sh")})!=VOID)
assert(systcm.which("systcm_nonexistent_program_9382741")==VOID)
''',
 }
 if os.name!="nt":
  real=d/"real"; (real/"sub").mkdir(parents=True)
  alias=d/"alias"; alias.symlink_to(real/"sub",target_is_directory=True)
  wrong=d/"target.txt"; correct=real/"target.txt"
  cases["symlink-parent"]=f'''
var r:(dct)=systcm.atomicWrite({lit(alias/".."/"target.txt")},"after")
assert(r["committed"] AND r["bytes"]==5)
'''
 for mode,vm,loc,clvs in [('generic','0','0','1'),('typed','1','0','1'),('optimized','1','1','1'),('typed-unpacked','1','0','0')]:
  for name,src in cases.items():
   if name=="symlink-parent":
    wrong.write_text("wrong-before"); correct.write_text("correct-before")
   script.write_text('addm //systcm,Console//\n#[systcm,Console]#.init()\n'+src+'Console.println("UTIL_OK")\n',encoding="utf-8")
   r=subprocess.run([str(engine),str(script)],cwd=td,env={**os.environ,"LUMINO_VM":vm,"LUMINO_LVM_LOCAL":loc,"LUMINO_CLVS":clvs},capture_output=True,encoding="utf-8",timeout=30)
   assert r.returncode==0 and r.stdout.strip()=="UTIL_OK",(mode,name,r.stdout,r.stderr)
   if name=="atomic-write":assert file.read_bytes()==bytes([0,255,1,2,])
   if name=="symlink-parent":assert wrong.read_text()=="wrong-before" and correct.read_text()=="after"
   print("PASS",mode,name,flush=True)
 assert not any(d.glob(".systcm-*.tmp"))
 print(f"{len(cases)*4}/{len(cases)*4} native utility cases passed")
