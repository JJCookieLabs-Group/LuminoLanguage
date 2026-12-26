import hashlib,json,os,pathlib,subprocess,sys,tempfile
exe=pathlib.Path(sys.argv[1]).resolve()
runtime=subprocess.check_output([exe,"--runtime-version"],text=True).strip()
def digest(s):return hashlib.sha256(s).hexdigest()
with tempfile.TemporaryDirectory() as temp:
    root=pathlib.Path(temp)
    reg=root/"registry"
    dest=reg/"packages"/"testpkg"
    dest.mkdir(parents=True)
    env=dict(os.environ,LPM_REGISTRY=str(reg),LUMINO_PACKAGES=str(root/"installed"))
    # Installation path is controlled by LPM's real environment convention.
    env["LUMINO_PACKAGE_DIR"]=str(root/"installed")
    candidates=[]
    for version,rg,file in [("1.9.0",">=2.3.0 <2.6.0","1.9.0.lmpkg"),("1.10.0",">=2.5.0 <2.6.0","1.10.0.lmpkg"),("1.10.0",">=2.6.0 <2.7.0","1.10.0-lm26.lmpkg")]:
        raw=json.dumps(dict(format="lmpkg-1",name="testpkg",version=version,lumino="2.3-dev1",runtime_range=rg,source="var x:(int)=1\n",dependencies={})).encode()
        (dest/file).write_bytes(raw)
        candidates.append(dict(version=version,lumino=rg,file=file,sha256=digest(raw)))
    manifest=json.dumps(dict(format="lpr-versions-1",name="testpkg",versions=candidates)).encode()
    (dest/"version.json").write_bytes(manifest)
    (reg/"registry.json").write_text(json.dumps(dict(format="lpr-1",packages={"testpkg":{"latest":"1.10.0","versions":{},"version_manifest_sha256":digest(manifest)}})))
    def run(*args,ok=True):
        p=subprocess.run([exe,*args],cwd=root,env=env,text=True,capture_output=True,timeout=30)
        print(p.stdout,p.stderr)
        assert (p.returncode==0)==ok,(args,p.returncode)
        return p.stdout+p.stderr
    try:
        assert "compatible" in run("versions","testpkg")
        expected="1.10.0-lm26.lmpkg" if runtime.startswith("2.6.") else "1.10.0.lmpkg" if runtime.startswith("2.5.") else "1.9.0.lmpkg"
        assert expected in run("install","testpkg")
        run("verify","testpkg")
        run("install","testpkg@9.0.0",ok=False)
        (dest/"version.json").write_bytes(manifest+b" ")
        assert "SHA-256" in run("install","testpkg",ok=False)
    finally:
        run("uninstall","testpkg")
print("LPR integration OK",runtime)
