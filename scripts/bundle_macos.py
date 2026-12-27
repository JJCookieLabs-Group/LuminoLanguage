"""Relocate Homebrew dylibs into a runtime-only macOS archive."""
import pathlib, subprocess, shutil, sys, os
root=pathlib.Path(sys.argv[1]).resolve()
lib=root/"lib";lib.mkdir(exist_ok=True)
licenses=root/"licenses";licenses.mkdir(exist_ok=True)
def cmd(*args): return subprocess.check_output(args,text=True)
def deps(p):
    return [l.strip().split(" (compatibility version")[0] for l in cmd("otool","-L",str(p)).splitlines()[1:]]
def run(*a): subprocess.run(a,check=True)
def system(s):return s.startswith(("/usr/lib/","/System/Library/"))
def resolve(s,origin):
    if s.startswith("@loader_path/"):return (origin.parent/s[len("@loader_path/"):]).resolve()
    if s.startswith("@rpath/"):
        lines=cmd("otool","-l",str(origin)).splitlines()
        for i,line in enumerate(lines):
            if line.strip()=="cmd LC_RPATH":
                path=lines[i+2].strip().split(" (offset",1)[0].removeprefix("path ")
                path=path.replace("@loader_path",str(origin.parent)).replace("@executable_path",str(origin.parent))
                candidate=pathlib.Path(path)/s[len("@rpath/"):]
                if candidate.exists():return candidate.resolve()
        raise RuntimeError(f"Unresolved dylib {s} in {origin}")
    return pathlib.Path(s).resolve()
pending=[(root/"lumino",root/"lumino"),(root/"lpm",root/"lpm"),(root/"native-build/lumWebsite.dylib",root/"native-build/lumWebsite.dylib")]
seen={};signed=[]
while pending:
    dest,origin=pending.pop(0)
    if dest in seen:
        if seen[dest]!=origin:raise RuntimeError(f"Library name collision: {dest}")
        continue
    seen[dest]=origin;changes=[]
    ident=cmd("otool","-D",str(origin)).splitlines()[1:]
    identities={s.strip() for s in ident}
    for dep in deps(origin):
        if system(dep) or dep in identities:continue
        real=resolve(dep,origin)
        if real==origin.resolve():continue # dylib's own identity
        if not real.is_file():raise RuntimeError(f"Missing library: {dep}")
        target=lib/real.name
        if target in seen and seen[target]!=real:raise RuntimeError(f"Library name collision: {target}")
        if not target.exists():
            shutil.copy2(real,target);target.chmod(0o755)
            for parent in real.parents:
                if parent.parent.name=="Cellar":
                    name=parent.parts[-2]
                    for pat in ("LICENSE*","COPYING*","NOTICE*","COPYRIGHT*"):
                        for f in parent.glob(pat):
                            if f.is_file():
                                out=licenses/name;out.mkdir(exist_ok=True);shutil.copy2(f,out/f.name)
                    break
        pending.append((target,real));changes.extend(["-change",dep,"@executable_path/lib/"+target.name])
    if dest.parent==lib:changes.extend(["-id","@executable_path/lib/"+dest.name])
    if changes:run("install_name_tool",*changes,str(dest))
    signed.append(dest)
for p in reversed(signed):
    run("codesign","--force","--sign","-",str(p))
    run("codesign","--verify","--strict",str(p))
    for dep in deps(p):
        if system(dep):continue
        if not dep.startswith("@executable_path/lib/") or not (root/"lib"/pathlib.Path(dep).name).is_file():
            raise RuntimeError(f"Unbundled dependency: {p}: {dep}")
print("MACOS_BUNDLE_OK",len(signed),"Mach-O files")
