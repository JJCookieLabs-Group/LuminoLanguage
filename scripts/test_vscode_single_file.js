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
// The thin extension exposes Run and opt-in desktop file icons, not task providers.
const meta=require('../vscode-extension/package.json');
assert.equal(meta.preview,false);
assert.deepEqual(Object.keys(meta.contributes.configuration.properties),['lumino.executablePath']);
for(const obsolete of ['keybindings','snippets'])assert.equal(meta.contributes[obsolete],undefined);
assert.equal(meta.contributes.commands.length,2);
assert.equal(meta.contributes.commands[1].command,'lumino.installWindowsFileIcons');
assert.equal(meta.contributes.commands[0].command,'lumino.runFile');
assert.equal(meta.contributes.commands[0].icon,'$(play)');
assert.equal(meta.contributes.menus['editor/title'][0].command,'lumino.runFile');
assert.match(meta.contributes.menus['editor/title'][0].when,/isWorkspaceTrusted/);
assert.deepEqual(meta.contributes.breakpoints,[{language:'lumino'}]);
assert.deepEqual(meta.contributes.languages[0].icon,{light:'./images/file-lmno.png',dark:'./images/file-lmno.png'});
assert.equal(meta.contributes.iconThemes[0].id,'lumino-files');
const fileIcons=JSON.parse(require('node:fs').readFileSync(path.join(__dirname,'../vscode-extension/images/lumino-icon-theme.json'),'utf8'));
assert.deepEqual(meta.contributes.languages[1].extensions,['.lasm']);
assert.deepEqual(meta.contributes.languages[1].icon,{light:'./images/file-lasm.png',dark:'./images/file-lasm.png'});
assert.deepEqual(fileIcons.fileExtensions,{lmno:'_lmno',lasm:'_lasm'});
assert.equal(fileIcons.languageIds,undefined);
assert.equal(fileIcons.showLanguageModeIcons,true);
const debug=meta.contributes.debuggers[0];
assert.equal(debug.type,'lumino');
assert.equal(debug.initialConfigurations[0].program,'${file}');
assert.equal(meta.luminoRuntimeVersion,undefined);
console.log('Thin VS Code language/debugger manifest and repository-only standalone helpers passed.');

// Drive the registered command exactly as the editor button does.
(async()=>{
 const fs=require('node:fs'),os=require('node:os');
 const tmp=fs.mkdtempSync(path.join(os.tmpdir(),'lumino-run-'));
 let handler,terminals=[],messages=[],saves=0,shows=0,configured='';
 const p=path.join(tmp,"a & b ' 中文.LMNO");
 fs.writeFileSync(p,'from #Console# use {println(42)}');
 const doc={languageId:'lumino',uri:{scheme:'file',fsPath:p},isDirty:true,save:async()=>{saves++;return true;}};
 const v={workspace:{isTrusted:true,getConfiguration:()=>({get:()=>configured})},
  window:{activeTextEditor:{document:doc},showWarningMessage:m=>messages.push(m),showErrorMessage:m=>messages.push(m),
   createTerminal:o=>{terminals.push(o);return{show:()=>shows++};}},
  commands:{registerCommand:(id,h)=>{assert(['lumino.runFile','lumino.installWindowsFileIcons'].includes(id));if(id==='lumino.runFile')handler=h;return{};}},
  languages:{registerCompletionItemProvider:()=>({})},
  debug:{registerDebugConfigurationProvider:()=>({}),registerDebugAdapterDescriptorFactory:()=>({})}};
 const load=Module._load;
 Module._load=function(id,...args){return id==='vscode'?v:load.call(this,id,...args);};
 try{require('../vscode-extension/extension').activate({subscriptions:[]});}finally{Module._load=load;}
 try{
  await handler();assert.equal(saves,1);assert.equal(shows,1);assert.equal(terminals[0].cwd,tmp);
  configured=process.execPath;doc.isDirty=false;await handler();
  assert.equal(saves,1);assert.equal(shows,2);
  assert.deepEqual(terminals[1],S.options('Run '+path.basename(p),configured,[p],tmp));
  v.workspace.isTrusted=false;await handler();assert.equal(shows,2);assert.match(messages.pop(),/Trust/);
  v.workspace.isTrusted=true;doc.isDirty=true;doc.save=async()=>false;await handler();assert.equal(shows,2);
  doc.isDirty=false;doc.uri.scheme='untitled';await handler();assert.equal(shows,2);assert.match(messages.pop(),/saved/);
  doc.uri.scheme='file';doc.languageId='plaintext';await handler();assert.equal(shows,2);assert.match(messages.pop(),/saved/);
  const lasm=path.join(tmp,"a & b 中文.lasm");fs.writeFileSync(lasm,'CONST 42\nCALL println 1\nHALT\n');
  doc.uri.fsPath=lasm;doc.languageId='lumino-assembly';await handler();
  assert.equal(shows,3);assert.deepEqual(terminals[2],S.options('Run '+path.basename(lasm),configured,[lasm],tmp));

  // Real shell execution, with Unicode and metacharacters, stdin, exit status.
  const probe=path.join(tmp,'probe.js');
  fs.writeFileSync(probe,'const fs=require("fs");if(!fs.existsSync(process.argv[2]))process.exit(8);const b=Buffer.alloc(1);if(fs.readSync(0,b,0,1,null)!==1||b[0]!==88)process.exit(9);console.log("RUN_PROBE_OK");process.exit(7)');
  const opts=S.options('Run',process.execPath,[probe,p],tmp);
  const r=cp.spawnSync(opts.shellPath,opts.shellArgs,{cwd:opts.cwd,input:'X\n\n',encoding:'utf8',timeout:15000});
  assert.equal(r.status,7,r.stdout+'\n'+r.stderr);
  assert.match(r.stdout,/RUN_PROBE_OK/);assert.match(r.stdout,/Exit code: 7/);
  console.log('RUN_BUTTON_OK trust, save, single-file, custom runtime, arguments, stdin, exit status.');
 }finally{fs.rmSync(tmp,{recursive:true,force:true});}
})().catch(error=>{console.error(error);process.exitCode=1;});
