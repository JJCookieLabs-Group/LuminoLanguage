"""Package the thin, platform-neutral Lumino language/run/debugger extension."""
from pathlib import Path
import json, sys, zipfile, re, xml.etree.ElementTree as ET

ROOT=Path(__file__).resolve().parents[1]
EXT=ROOT/'vscode-extension'
MANIFESTS=('extension.vsixmanifest','[Content_Types].xml')
# Explicit allowlist: repository-side legacy helpers remain available to engine
# regression tests, but are never included in the extension.
FILES=('package.json','extension.js','standalone.js','debug-adapter.js','language.js','members.json',
       'language-configuration.json','syntaxes/lumino.tmLanguage.json','lasm-language-configuration.json',
       'syntaxes/lasm.tmLanguage.json','windows-icons.js',
       'images/logo.png','images/logo.ico','images/file-lmno.png','images/file-lmno.ico','images/file-lasm.png','images/file-lasm.ico','images/file-lasm.svg','images/lumino-icon-theme.json','images/generic-file.svg','images/generic-folder.svg','README.md','CHANGELOG.md')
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
        assert set(meta['activationEvents'])=={'onLanguage:lumino','onLanguage:lumino-assembly','onDebugResolve:lumino','onDebug:lumino','onCommand:lumino.runFile','onCommand:lumino.installWindowsFileIcons'}
        assert 'luminoRuntimeVersion' not in meta
        c=meta['contributes']
        assert set(c)=={'languages','grammars','configuration','breakpoints','debuggers','iconThemes','commands','menus'}
        assert c['commands']==[{'command':'lumino.runFile','title':'Run Lumino File','category':'Lumino','icon':'$(play)','enablement':'isWorkspaceTrusted && (editorLangId == lumino || editorLangId == lumino-assembly) && resourceScheme == file'},
                              {'command':'lumino.installWindowsFileIcons','title':'Install Windows File Icons','category':'Lumino','enablement':'isWindows && isWorkspaceTrusted'}]
        assert c['menus']['editor/title']==[{'command':'lumino.runFile','when':'(resourceLangId == lumino || resourceLangId == lumino-assembly) && resourceScheme == file && isWorkspaceTrusted','group':'navigation@1'}]
        assert len(c['languages'])==2
        assert c['languages'][0]['extensions']==['.lmno']
        assert c['languages'][1]['extensions']==['.lasm']
        assert c['languages'][1]['configuration']=='./lasm-language-configuration.json'
        assert c['languages'][0]['configuration']=='./language-configuration.json'
        assert meta['icon']=='images/logo.png'
        assert c['languages'][0]['icon']=={'light':'./images/file-lmno.png','dark':'./images/file-lmno.png'}
        assert c['languages'][1]['icon']=={'light':'./images/file-lasm.png','dark':'./images/file-lasm.png'}
        assert c['iconThemes']==[{'id':'lumino-files','label':'Lumino Files (.lmno, .lasm)','path':'./images/lumino-icon-theme.json'}]
        theme=json.loads(z.read('extension/images/lumino-icon-theme.json'))
        assert theme['fileExtensions']=={'lmno':'_lmno','lasm':'_lasm'} and 'languageIds' not in theme
        assert theme['showLanguageModeIcons'] is True
        assert theme['iconDefinitions']['_lmno']['iconPath']=='./file-lmno.png'
        for definition in theme['iconDefinitions'].values():
            assert 'extension/images/'+definition['iconPath'].removeprefix('./') in EXPECTED
        assert theme['iconDefinitions']['_lasm']['iconPath']=='./file-lasm.png'
        assert z.read('extension/images/file-lasm.svg').lstrip().startswith(b'<svg')
        for name in ('logo','file-lmno','file-lasm'):
            assert z.read('extension/images/'+name+'.png').startswith(b'\x89PNG\r\n\x1a\n')
            assert z.read('extension/images/'+name+'.ico').startswith(b'\x00\x00\x01\x00')
        assert len(c['grammars'])==2
        assert c['grammars'][0]['path']=='./syntaxes/lumino.tmLanguage.json'
        assert c['grammars'][1]['path']=='./syntaxes/lasm.tmLanguage.json'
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
        lasm=json.loads(z.read('extension/syntaxes/lasm.tmLanguage.json'))
        assert lasm['scopeName']=='source.lumino-assembly' and lasm['patterns']
        json.loads(z.read('extension/lasm-language-configuration.json'))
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
