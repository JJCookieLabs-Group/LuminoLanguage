'use strict';
const assert=require('node:assert/strict');
const cp=require('node:child_process');
const path=require('node:path');
const Module=require('node:module');
const S=require('../vscode-extension/standalone');
const language=require('../vscode-extension/language');
const multi='addm //lumlan, math, time// as //math: m, time: clock//';
assert.deepEqual({...language.aliases(multi)},{lumlan:'lumlan',m:'math',clock:'time'});
assert(language.candidates(multi,'#[lumlan, m').some(x=>x.name==='m'));
assert(language.candidates(multi,'m.sq').some(x=>x.name==='sqrt'));
assert(language.candidates(multi,'addm //math, ti').some(x=>x.name==='time'));

const exe='C:\\Program Files\\Lumino\\lumino.exe';
const args=["C:\\Users\\O'Neil\\a & b 中文.lmno"];
const cwd=path.win32.dirname(args[0]);
const win=S.options('Run',exe,args,cwd,'win32',{SystemRoot:'C:\\Windows'});
assert.equal(win.cwd,cwd);assert.equal(win.shellPath,'C:\\Windows\\System32\\WindowsPowerShell\\v1.0\\powershell.exe');
const source=Buffer.from(win.shellArgs[3],'base64').toString('utf16le');
const payload=source.match(/FromBase64String\('([A-Za-z0-9+/=]+)'\)/)[1];
assert.deepEqual(JSON.parse(Buffer.from(payload,'base64').toString('utf8')),{exe,args});
assert(!source.includes(args[0]));
if(process.platform!=='win32'){
 const command=S.options('Run',process.execPath,['-e','console.log(process.argv[1]);process.exit(7)',"a & b ' 中文"],process.cwd(),'linux');
 const r=cp.spawnSync(command.shellPath,command.shellArgs,{cwd:command.cwd,input:'\n',encoding:'utf8'});
 assert.equal(r.status,7);assert.match(r.stdout,/a & b ' 中文/);assert.match(r.stdout,/Exit code: 7/);
}
// The thin extension exposes no editor commands or task providers.
const meta=require('../vscode-extension/package.json');
assert.deepEqual(Object.keys(meta.contributes.configuration.properties),['lumino.executablePath']);
for(const obsolete of ['commands','menus','keybindings','snippets'])assert.equal(meta.contributes[obsolete],undefined);
assert.deepEqual(meta.contributes.breakpoints,[{language:'lumino'}]);
assert.deepEqual(meta.contributes.languages[0].icon,{light:'./images/logo.png',dark:'./images/logo.png'});
assert.equal(meta.contributes.iconThemes[0].id,'lumino-files');
const fileIcons=JSON.parse(require('node:fs').readFileSync(path.join(__dirname,'../vscode-extension/images/lumino-icon-theme.json'),'utf8'));
assert.deepEqual(fileIcons.fileExtensions,{lmno:'_lmno'});
assert.equal(fileIcons.languageIds,undefined);
assert.equal(fileIcons.showLanguageModeIcons,true);
const debug=meta.contributes.debuggers[0];
assert.equal(debug.type,'lumino');
assert.equal(debug.initialConfigurations[0].program,'${file}');
assert.equal(meta.luminoRuntimeVersion,undefined);
console.log('Thin VS Code language/debugger manifest and repository-only standalone helpers passed.');
