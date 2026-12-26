"""Portable integration tests: use disposable child processes and temporary dirs."""
from pathlib import Path
import json, os, subprocess, sys, tempfile, time
engine=Path(sys.argv[1]).resolve()
lpm=Path(sys.argv[2]).resolve() if len(sys.argv)>2 else None
def lit(s): return json.dumps(str(s),ensure_ascii=False)
def check(cmd,**kwargs):
    p=subprocess.run(cmd,capture_output=True,text=True,encoding="utf-8",errors="replace",timeout=30,**kwargs)
    assert p.returncode==0,(cmd,p.stdout,p.stderr)
    return p.stdout
assert "Lumino 2.6.2" in check([str(engine),"--version"])
if lpm:
    assert check([str(lpm),"--runtime-version"]).strip()=="2.6.2"
    assert "systcm 2.6.2 (internal)" in check([str(lpm),"list","--int"])
py=lit(sys.executable)
quoted_arg='a b; echo literal & "quoted" \\'
shellcmd="echo hello & echo error 1>&2 & exit /b 7" if os.name=="nt" else "printf hello; printf error >&2; exit 7"
with tempfile.TemporaryDirectory(prefix="systcm test ",dir=engine.parent) as td:
    d=Path(td);work=d/"work space é";work.mkdir()
    f=d/"test.lmno"
    def ex(code,more="",timeout=5000,cwd=None):
        opts=f",{timeout}"+(","+lit(cwd) if cwd is not None else "")
        return f"systcm.exec({py},[{lit('-c')},{lit(code)}{more}]{opts})"
    cases={
      "capture-code":f'''var r:(dct)={ex("import sys; sys.stdout.write('Bonjour'); sys.stderr.write('Erreur'); sys.exit(7)")}
assert(r["code"]==7 AND r["stdout"]=="Bonjour" AND r["stderr"]=="Erreur")
assert(NOT r["timed_out"] AND NOT r["truncated"])
''',
      "direct-argv":f'''var r:(dct)={ex("import sys; sys.stdout.write(sys.argv[1])",","+lit(quoted_arg))}
assert(r["code"]==0 AND r["stdout"]=={lit(quoted_arg)})
''',
      "working-directory":f'''var r:(dct)={ex("import os; print(os.path.basename(os.getcwd()))",cwd=work)}
assert(r["code"]==0 AND "work space" in r["stdout"])
''',
      "relative-executable":f'''var r:(dct)=systcm.exec({lit(os.path.relpath(engine,work))},["--version"],5000,{lit(work)})
assert(r["code"]==0 AND "Lumino 2.6.2" in r["stdout"])
''',
      "utf8-capture-boundary":f'''var r:(dct)={ex("import sys; sys.stdout.buffer.write(bytes([195,169])*4194303 + b'A' + bytes([195,169]))")}
assert(r["code"]==0 AND r["stdout_truncated"] AND r["stdout"].len()==4194304 AND r["stdout"][-1]=="A")
''',
      "timeout":f'''var r:(dct)={ex("import time; print('before',flush=True); time.sleep(5)",timeout=1000)}
assert(r["code"]==124 AND r["timed_out"] AND "before" in r["stdout"])
assert(r["elapsed_ms"]<4500.0)
''',
      "shell":f'''var r:(dct)=systcm.run({lit(shellcmd)},5000)
assert(r["code"]==7 AND "hello" in r["stdout"] AND "error" in r["stderr"])
''',
      "dual-pipes":f'''var r:(dct)={ex("import sys; sys.stdout.write('A'*150000); sys.stderr.write('B'*200000)")}
assert(r["code"]==0 AND r["stdout"].len()==150000 AND r["stderr"].len()==200000)
''',
      "bounded-capture":f'''var r:(dct)={ex("import sys; sys.stdout.write('A'*9000000)")}
assert(r["code"]==0 AND r["stdout"].len()==8388608 AND r["stdout_truncated"] AND NOT r["stderr_truncated"])
''',
      "invalid-input":'''var caught:(bool)=FALSE
try:{systcm.exec("systcm_executable_that_does_not_exist_9321",[],1000)}except():{caught=TRUE}
assert(caught)
caught=FALSE
try:{systcm.run("echo no",0)}except():{caught=TRUE}
assert(caught)
caught=FALSE
try:{systcm.exec("echo",[1],1000)}except():{caught=TRUE}
assert(caught)
''',
      "selective-import":'''from //systcm// load {available}
assert(available())
assert(from #systcm# use {available()})
''',
    }
    marker=work/"descendant.txt"
    if os.name!="nt":
        cases["descendant-cleanup"]=f'''var r:(dct)=systcm.run("(sleep 0.4; printf done > descendant.txt) >/dev/null 2>&1 &",5000,{lit(work)})
assert(r["code"]==0)
'''
    # User's normal native VM, Generic, Typed, and Optimized.
    for mode,env_override in [
        ("typed-unpacked",{"LUMINO_VM":"1","LUMINO_LVM_LOCAL":"0","LUMINO_CLVS":"0"}),("generic",{"LUMINO_VM":"0","LUMINO_LVM_LOCAL":"0"}),
        ("typed",{"LUMINO_VM":"1","LUMINO_LVM_LOCAL":"0"}),
        ("optimized",{"LUMINO_VM":"1","LUMINO_LVM_LOCAL":"1"})
    ]:
        for name,src in cases.items():
            f.write_text("addm //systcm,Console//\n#[systcm,Console]#.init()\nassert(systcm.available())\n"+src+'Console.println("SYSTCM_OK")\n',encoding="utf-8")
            env={**os.environ,**env_override,"PYTHONUTF8":"1"}
            if name=="descendant-cleanup":marker.unlink(missing_ok=True)
            p=check([str(engine),str(f)],cwd=d,env=env)
            assert p.strip()=="SYSTCM_OK",(mode,name,p)
            if name=="descendant-cleanup":
                time.sleep(0.6)
                assert not marker.exists(),(mode,name)
            print("PASS",mode,name,flush=True)
    print(f"{len(cases)*4}/{len(cases)*4} integrated command tests passed")
