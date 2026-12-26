"""Package the thin, platform-neutral Lumino language/run/debugger extension."""
from pathlib import Path
import json, sys, zipfile, re, xml.etree.ElementTree as ET

ROOT=Path(__file__).resolve().parents[1]
EXT=ROOT/'vscode-extension'
MANIFESTS=('extension.vsixmanifest','[Content_Types].xml')
# Explicit allowlist: repository-side legacy helpers remain available to engine
# regression tests, but are never included in the extension.
FILES=('package.json','extension.js','standalone.js','debug-adapter.js','language.js','members.json',
       'language-configuration.json','syntaxes/lumino.tmLanguage.json',
       'images/logo.png','images/logo.ico','images/file-lmno.png','images/file-lmno.ico','images/lumino-icon-theme.json','images/generic-file.svg','images/generic-folder.svg','README.md','CHANGELOG.md')
EXPECTED=set(MANIFESTS)|{'extension/'+p for p in FILES}

def validate(out):
    with zipfile.ZipFile(out) as z:
        assert len(z.namelist())==len(EXPECTED) and set(z.namelist())==EXPECTED,z.namelist()
        assert z.testzip() is None
        meta=json.loads(z.read('extension/package.json'))
        ns={'v':'http://schemas.microsoft.com/developer/vsx-schema/2011'}
        identity=ET.fromstring(z.read('extension.vsixmanifest')).find('.//v:Identity',ns)
        assert identity is not None
        assert identity.attrib['Version']==meta['version'] and identity.attrib['Id']==meta['name']
        assert identity.attrib['Publisher']==meta['publisher']
        gallery=ET.fromstring(z.read('extension.vsixmanifest')).find('.//v:GalleryFlags',ns)
        assert gallery is not None and gallery.text=='Public'
        assert not any(x.attrib.get('Id')=='Microsoft.VisualStudio.Code.PreRelease' and x.attrib.get('Value','').lower()=='true' for x in ET.fromstring(z.read('extension.vsixmanifest')).iter())
        assert re.fullmatch(r'\d+\.\d+\.\d+',meta['version'])
        assert meta.get('main')=='./extension.js' and meta.get('preview') is False
        assert set(meta['activationEvents'])=={'onLanguage:lumino','onDebugResolve:lumino','onDebug:lumino','onCommand:lumino.runFile'}
        assert 'luminoRuntimeVersion' not in meta
        c=meta['contributes']
        assert set(c)=={'languages','grammars','configuration','breakpoints','debuggers','iconThemes','commands','menus'}
        assert c['commands']==[{'command':'lumino.runFile','title':'Run Lumino File','category':'Lumino','icon':'$(play)','enablement':'isWorkspaceTrusted && editorLangId == lumino && resourceScheme == file'}]
        assert c['menus']['editor/title']==[{'command':'lumino.runFile','when':'resourceLangId == lumino && resourceScheme == file && isWorkspaceTrusted','group':'navigation@1'}]
        assert c['languages'][0]['extensions']==['.lmno']
        assert c['languages'][0]['configuration']=='./language-configuration.json'
        assert meta['icon']=='images/logo.png'
        assert c['languages'][0]['icon']=={'light':'./images/logo.png','dark':'./images/logo.png'}
        assert c['iconThemes']==[{'id':'lumino-files','label':'Lumino Files (.lmno)','path':'./images/lumino-icon-theme.json'}]
        theme=json.loads(z.read('extension/images/lumino-icon-theme.json'))
        assert theme['fileExtensions']=={'lmno':'_lmno'} and 'languageIds' not in theme
        assert theme['showLanguageModeIcons'] is True
        assert theme['iconDefinitions']['_lmno']['iconPath']=='./file-lmno.png'
        for definition in theme['iconDefinitions'].values():
            assert 'extension/images/'+definition['iconPath'].removeprefix('./') in EXPECTED
        for name in ('logo','file-lmno'):
            assert z.read('extension/images/'+name+'.png').startswith(b'\x89PNG\r\n\x1a\n')
            assert z.read('extension/images/'+name+'.ico').startswith(b'\x00\x00\x01\x00')
        assert c['grammars'][0]['path']=='./syntaxes/lumino.tmLanguage.json'
        assert c['breakpoints']==[{'language':'lumino'}]
        assert set(c['configuration']['properties'])=={'lumino.executablePath'}
        assert c['configuration']['properties']['lumino.executablePath']['default']==''
        dbg=c['debuggers'][0]
        assert len(c['debuggers'])==1 and dbg['type']=='lumino' and dbg['languages']==['lumino']
        assert set(dbg['configurationAttributes']['launch']['properties'])=={'program','cwd','stopOnEntry'}
        assert dbg['initialConfigurations'][0]['program']=='${file}'
        assert dbg['initialConfigurations'][0]['request']=='launch'
        assert 'program' not in dbg and 'runtime' not in dbg  # inline adapter, no executable
        grammar=json.loads(z.read('extension/syntaxes/lumino.tmLanguage.json'))
        assert grammar['scopeName']=='source.lumino' and grammar['patterns']
        json.loads(z.read('extension/language-configuration.json'))
        for path in z.namelist():
            assert not path.lower().endswith(('.exe','.dll','.so','.dylib','.hpp','.lmpkg','.bat'))
            assert '/runtime/' not in path and '/sdk/' not in path
        return meta

def build(out):
    for name in (*MANIFESTS,*FILES):
        assert (EXT/name).is_file() and not (EXT/name).is_symlink(),name
    out.parent.mkdir(parents=True,exist_ok=True)
    with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
        for name in MANIFESTS:z.write(EXT/name,name)
        for name in FILES:z.write(EXT/name,'extension/'+name)
    meta=validate(out)
    print(f'THIN_VSIX_OK {meta["version"]} {out.stat().st_size} bytes, {len(EXPECTED)} entries, no runtime/SDK: {out}')

if __name__=='__main__':
    if len(sys.argv)!=2:raise SystemExit('Usage: package_vsix.py OUTPUT.vsix (no runtime directory required)')
    build(Path(sys.argv[1]).resolve())
