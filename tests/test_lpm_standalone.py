"""One independent LPM binary, two actual Lumino 2.6 runtimes.
Check version routing, stale package upgrades, and installation integrity.
"""
import hashlib,json,os,pathlib,subprocess,sys,tempfile,shutil
new=pathlib.Path(sys.argv[1]).resolve()
runtimes=[pathlib.Path(x).resolve() for x in sys.argv[2:]]
assert len(runtimes)>=2
sha=lambda b:hashlib.sha256(b).hexdigest()
suffix=".exe" if os.name=="nt" else ""
def run(exe,*a,env=None,ok=True):
    p=subprocess.run([str(exe),*map(str,a)],env=env,capture_output=True,text=True,timeout=30)
    assert (p.returncode==0)==ok,(exe,a,p.returncode,p.stdout,p.stderr)
    return p.stdout+p.stderr
with tempfile.TemporaryDirectory(prefix="LPM test é ") as td:
    root=pathlib.Path(td)
    reg=root/"registry"
    dest=reg/"packages"/"compatcheck";dest.mkdir(parents=True)
    records=[]
    for tag,version,rg in [("old","1.0.0",">=2.6.0 <2.6.2"),("new","1.0.1",">=2.6.2 <2.7.0")]:
        raw=json.dumps(dict(format="lmpkg-1",name="compatcheck",version=version,lumino="2.3-dev1",runtime_range=rg,source='var marker:(string)="'+tag+'"\n',dependencies={})).encode()
        f=version+".lmpkg";(dest/f).write_bytes(raw)
        records.append(dict(version=version,lumino=rg,file=f,sha256=sha(raw)))
    manifest=json.dumps(dict(format="lpr-versions-1",name="compatcheck",versions=records)).encode()
    (dest/"version.json").write_bytes(manifest)
    (reg/"registry.json").write_text(json.dumps(dict(format="lpr-1",packages={"compatcheck":dict(latest="1.0.1",versions={},version_manifest_sha256=sha(manifest))})))
    home=root/"shared_packages"
    env=dict(os.environ,LUMINO_HOME=str(home),LPM_REGISTRY=str(reg))
    # Windows runtime depends on the accompanying CRT and libstdc++ DLLs.
    for i,src in enumerate(runtimes):
        setup=root/f"install {i} é";setup.mkdir()
        runtime=setup/("lumino"+suffix);p=setup/("lpm"+suffix)
        shutil.copy2(src,runtime);shutil.copy2(new,p)
        if os.name=="nt":
            for dll in src.parent.glob("*.dll"):shutil.copy2(dll,setup/dll.name)
        hash_before=sha(runtime.read_bytes())
        version=run(runtime,"--version").split()[1]
        assert run(p,"--runtime-version").strip()==version
        assert run(p,"--version").startswith("LPM 0.3.1")
        assert sha(p.read_bytes())==sha(new.read_bytes())
        assert run(p,"--native-abi").startswith("lumino-private-9-")
        print("PASS detected",version)
        want="1.0.0" if int(version.split(".")[2])<2 else "1.0.1"
        assert ("systcm" in run(p,"list","--int"))==(want=="1.0.1")
        if i==0:assert want in run(p,"install","compatcheck",env=env)
        else:
            assert "compatcheck 1.0.0" in run(p,"list",env=env)
            assert "Incompatible package" in run(p,"verify","compatcheck",env=env,ok=False)
            assert want in run(p,"update","compatcheck",env=env)
        assert f"compatcheck {want} OK" in run(p,"verify","compatcheck",env=env)
        assert sha(runtime.read_bytes())==hash_before
        print("PASS routing/update and unchanged runtime",version)
    missing=root/"missing";missing.mkdir();p=missing/("lpm"+suffix);shutil.copy2(new,p)
    assert run(p,"--version").startswith("LPM 0.3.1")
    assert "not found beside" in run(p,"--runtime-version",ok=False)
    assert "not found beside" in run(p,"install","compatcheck",env=env,ok=False)
    print("PASS fail closed without runtime")
print("Standalone LPM integration OK")
