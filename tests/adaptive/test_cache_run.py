"""Obsolete modes must fail without executing user source or touching existing caches."""
import os,subprocess,sys,tempfile
from pathlib import Path
engine=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(prefix="lm-removed-modes-") as tmp:
    root=Path(tmp);cache=root/"cache";cache.mkdir();keep=cache/"keep";keep.write_text("unchanged")
    source=root/"probe.lmno";source.write_text('from #Console# use {println(42)}\n')
    env=dict(os.environ,LUMINO_LEGACY="0",LUMINO_CACHE_DIR=str(cache))
    def check_cache(where):
        names=sorted(p.name for p in cache.iterdir())
        data=keep.read_bytes() if keep.is_file() else None
        assert names==["keep"] and data==b"unchanged",(where,names,data)
    check_cache("before execution")
    def run(*args):
        result=subprocess.run([str(engine),*map(str,args)],env=env,capture_output=True,text=True,timeout=30)
        check_cache(tuple(map(str,args)))
        return result
    for old in ("--cache-run","--cached-run","--disk-run","--instant-run","--incremental-run","--lazy-run","--profile","--profile-json","--cache-info","--cache-clear"):
        p=run(source,old);assert p.returncode and not p.stdout and "obsolete run option" in p.stderr,(old,p)
        # A delimiter always preserves program arguments, even if they look like flags.
        p=run(source,"--",old);assert p.returncode==0 and p.stdout.strip()=="42",p
    for old in ("--cache-info","--cache-clear"):
        p=run(old);assert p.returncode and "obsolete run option" in p.stderr,p
    check_cache("after obsolete options")
    help=run("--help");assert help.returncode==0
    for flag in ("--disk-cache","--progressive-run","--low-memory"):assert flag in help.stdout
    for old in ("--cached-run","--incremental-run","--lazy-run","--profile-json"):assert old not in help.stdout
    assert run(source,"--disk-cache","--progressive-run").returncode
    assert run(source,"--progressive-run","--progressive-run").returncode
    assert run("profile","--json",source).returncode==0
print("EXECUTION_MODE_CONTRACT_OK")
