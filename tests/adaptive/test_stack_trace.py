"""Opt-in exception-owned call stack; preserve execution and caught errors."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

engine=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(prefix="lm-stacktrace-") as tmp:
    source=Path(tmp)/"trace.lmno"
    source.write_text('''function bottom(;return:(VOID)):{
    raise("trace-marker")
}
function middle(;return:(VOID)):{
    bottom()
}
function top(;return:(VOID)):{
    middle()
}
top()
''',encoding="utf-8")
    def run(*options,env=None):
        return subprocess.run([str(engine),str(source),*options],capture_output=True,encoding="utf-8",errors="replace",env=dict(os.environ,LUMINO_LEGACY="0",**(env or {})),timeout=30)
    for vm,local in (("0","0"),("1","0"),("1","1")):
        env={"LUMINO_VM":vm,"LUMINO_LVM_LOCAL":local}
        plain=run(env=env); traced=run("--stack-trace",env=env)
        assert plain.returncode==traced.returncode==1,(plain,traced)
        assert plain.stdout==traced.stdout and "trace-marker" in plain.stderr
        assert traced.stderr.startswith(plain.stderr.rstrip()),(plain.stderr,traced.stderr)
        assert "Stack trace (observed calls, innermost first)" in traced.stderr,traced.stderr
        assert "bottom" in traced.stderr and "middle" in traced.stderr and "top" in traced.stderr and "called at line" in traced.stderr,traced.stderr
        assert "Stack trace" not in plain.stderr
    source.write_text("""function discarded(;return:(VOID)):{raise("handled")}
function finalError(;return:(VOID)):{raise("unhandled")}
try:{discarded()}except():{pass}
finalError()
""",encoding="utf-8")
    result=run("--stack-trace")
    assert result.returncode==1 and "unhandled" in result.stderr and "finalError" in result.stderr
    assert "discarded" not in result.stderr, result.stderr
    source.write_text("""addm //multitasks//
multitasks.init()
function workFailure(;return:(VOID)):{raise("worker-marker")}
var task:(int)=multitasks.thread("workFailure",())
multitasks.start(task)
multitasks.join(task)
assert(multitasks.getError(task).contains("Stack trace"))
assert(multitasks.getError(task).contains("workFailure"))
""",encoding="utf-8")
    result=run("--stack-trace")
    assert result.returncode==0,(result.stdout,result.stderr)
    source.write_text('exit(7)\n',encoding="utf-8")
    result=run("--stack-trace"); assert result.returncode==7 and "Stack trace" not in result.stderr
    source.write_text('var x:(int)=\n',encoding="utf-8")
    result=run("--stack-trace"); assert result.returncode==1 and "Stack trace" not in result.stderr
print("STACK_TRACE_OK")
