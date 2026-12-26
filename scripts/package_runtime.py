"""Make the separate Windows runtime download from the tested CI artifact."""
from pathlib import Path
import hashlib,sys,zipfile
ROOT_FILES=("lumino.exe","lpm.exe","libstdc++-6.dll","libgcc_s_seh-1.dll","libwinpthread-1.dll")
def build(dist:Path,out:Path):
    files={}
    for name in ROOT_FILES:
        p=dist/name
        if not p.is_file() or p.is_symlink():raise RuntimeError(f"Missing regular runtime file: {name}")
        # PE files must start with DOS signature; avoid shipping a placeholder.
        with p.open('rb') as f:
            if f.read(2)!=b'MZ':raise RuntimeError(f"Not a Windows executable: {name}")
        files[name]=p
    internal=dist/"packages"/"int"
    if not internal.is_dir() or internal.is_symlink():raise RuntimeError("Missing internal packages")
    for p in sorted(internal.rglob("*")):
        if p.is_symlink():raise RuntimeError(f"Symbolic link in internal packages: {p}")
        if p.is_file():
            name=p.relative_to(dist).as_posix()
            if any(part in ('','.','..') or ':' in part or '\\' in part for part in name.split('/')):
                raise RuntimeError(f"Invalid path: {name}")
            files[name]=p
    if not any(n.startswith("packages/int/") for n in files):raise RuntimeError("No internal package files")
    out.parent.mkdir(parents=True,exist_ok=True)
    with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
        for name,p in files.items():z.write(p,name)
    with zipfile.ZipFile(out) as z:
        if set(z.namelist())!=set(files) or z.testzip() is not None:raise RuntimeError("Archive verification failed")
    digest=hashlib.sha256(out.read_bytes()).hexdigest()
    Path(str(out)+".sha256").write_text(f"{digest}  {out.name}\n",encoding="ascii")
    print(f"RUNTIME_ZIP_OK {len(files)} files {out.stat().st_size} bytes SHA256 {digest}")
if __name__=="__main__":
    if len(sys.argv)!=3:raise SystemExit("Usage: package_runtime.py DIST OUTPUT.zip")
    build(Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve())
