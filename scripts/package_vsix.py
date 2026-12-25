"""Build the VSIX with the tested matching native Windows distribution."""
from pathlib import Path
import json,sys,zipfile,subprocess,re,xml.etree.ElementTree as ET
root=Path(__file__).resolve().parents[1]
ext=root/'vscode-extension'
dist=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).resolve()
meta=json.loads((ext/'package.json').read_text())
manifest=ET.parse(ext/'extension.vsixmanifest');ns={'v':'http://schemas.microsoft.com/developer/vsx-schema/2011'}
assert manifest.find('.//v:Identity',ns).attrib['Version']==meta['version']
for name in ['lumino.exe','lpm.exe','libstdc++-6.dll','libgcc_s_seh-1.dll','libwinpthread-1.dll']:
    assert (dist/name).is_file(),name
assert (dist/'sdk'/'native_abi.hpp').is_file()
version_output=subprocess.check_output([str(dist/'lumino.exe'),'--version'],cwd=dist,text=True,encoding='utf-8',timeout=30).strip()
runtime_version=meta.get('luminoRuntimeVersion',meta['version'])
assert runtime_version.split('-')[0]==meta['version'], (runtime_version,meta['version'])
assert re.match(r'^Lumino '+re.escape(runtime_version)+r'(?:\s|$)',version_output), (runtime_version,version_output)
with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
    for name in ['extension.vsixmanifest','[Content_Types].xml']: z.write(ext/name,name)
    for p in sorted(ext.rglob('*')):
        if p.is_file() and p.name not in ['extension.vsixmanifest','[Content_Types].xml']: z.write(p,'extension/'+p.relative_to(ext).as_posix())
    for p in sorted(dist.rglob('*')):
        if p.is_file() or p.is_dir(): z.write(p,'extension/runtime/windows-x64/'+p.relative_to(dist).as_posix())
    for p in sorted((dist/'sdk').rglob('*')):
        if p.is_file(): z.write(p,'extension/sdk/'+p.relative_to(dist/'sdk').as_posix())
with zipfile.ZipFile(out) as z: assert z.testzip() is None
print(out)
