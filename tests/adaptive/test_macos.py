"""macOS-specific native contracts, separate from portable regressions."""
from pathlib import Path
import json,subprocess,sys,tempfile
assert sys.platform=="darwin"
engine=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(prefix="lumino macOS é ") as tmp:
    source=Path(tmp)/"test.lmno"
    source.write_text('''addm //Console,OS,rescon,systcm//
#[Console,OS,rescon,systcm]#.init()
assert(OS.platform()=="macOS" AND NOT OS.islinux() AND NOT OS.iswindows())
assert(rescon.memory()>0 AND rescon.memory_peak()>0)
assert(rescon.memory_total()>0 AND rescon.memory_available()>0)
assert(systcm.secureBytes(32).len()==32)
var r:(dct)=systcm.exec("/bin/pwd",[],5000,'''+json.dumps(tmp,ensure_ascii=False)+''')
assert(r["code"]==0 AND "lumino macOS" in r["stdout"])
Console.println(42)
''',encoding="utf-8")
    p=subprocess.run([str(engine),"profile","--json",str(source)],capture_output=True,text=True,timeout=30)
    assert p.returncode==0 and p.stdout.strip()=="42",(p.stdout,p.stderr)
    info=json.loads(p.stderr.splitlines()[-1]);assert info["peak_rss_bytes"]>0 and info["initial_rss_bytes"]>0,info
print("ADAPTIVE_MACOS_OK")
