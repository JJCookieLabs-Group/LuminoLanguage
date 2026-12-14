"""Build package, verify install through a temporary registry and exercise Win32 controls."""
import hashlib, json, os, shutil, subprocess, sys, tempfile
from pathlib import Path
engine, lpm, dll, output = (Path(s).resolve() for s in sys.argv[1:5])
root = Path(__file__).resolve().parent
def run(args, cwd, env):
    p = subprocess.run([str(x) for x in args], cwd=cwd, env=env, capture_output=True, timeout=30)
    assert p.returncode == 0, (args, p.stdout, p.stderr)
    return p.stdout
with tempfile.TemporaryDirectory() as td:
    d = Path(td)
    env = os.environ | {"LUMINO_HOME": str(d/"home"), "LPM_REGISTRY": str(d/"registry")}
    shutil.copy2(dll, d/"LGUI.dll")
    shutil.copy2(root/"package.json", d/"package.json")
    run([lpm,"build"], d, env)
    pkg = d/"LGUI-1.1.0-windows-x64.lmpkg"
    manifest = json.loads(pkg.read_bytes())
    assert manifest["platform"] == "windows-x64" and manifest["name"] == "LGUI"
    registry = d/"registry"
    dest = registry/"packages"/"LGUI"/"1.1.0-windows-x64.lmpkg"
    dest.parent.mkdir(parents=True)
    shutil.copy2(pkg,dest)
    idx = {"format":"lpr-1","packages":{"LGUI":{"latest":"1.1.0","versions":{"1.1.0":{"platforms":{"windows-x64":{"sha256":hashlib.sha256(pkg.read_bytes()).hexdigest()}}}}}}}
    (registry/"registry.json").write_text(json.dumps(idx),encoding="utf-8")
    run([lpm,"install","LGUI"],d,env)
    assert b"LGUI 1.1.0 OK" in run([lpm,"verify","LGUI"],d,env)
    assert b"LGUI OK" in run([engine,root/"test.lmno"],d,env)
    output.mkdir(parents=True,exist_ok=True)
    shutil.copy2(pkg,output/pkg.name)
    print("PASS: LPM build/install/verify, native controls, callbacks with tuples, timer, window lifecycle")
