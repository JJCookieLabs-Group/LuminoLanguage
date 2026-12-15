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
const commands=new Map(),event=()=>({dispose(){}}),terminalCalls=[],taskCalls=[];
let folder,closed,saveCount=0,stopped=0,trust=true,dirty=true;
const file=path.resolve('example & test.lmno');
const doc={languageId:'lumino',uri:{scheme:'file',fsPath:file},get isDirty(){return dirty;},async save(){saveCount++;dirty=false;return true;}};
const mock={
 workspace:{get isTrusted(){return trust;},getConfiguration:()=>({get:(k,d)=>k==='checkOnType'||k==='autoAddToPath'?false:d}),getWorkspaceFolder:()=>folder,textDocuments:[],onDidOpenTextDocument:event,onDidChangeTextDocument:event,onDidSaveTextDocument:event,onDidCloseTextDocument:event,onDidGrantWorkspaceTrust:event,onDidChangeConfiguration:event},
 window:{activeTextEditor:{document:doc},createOutputChannel:()=>({appendLine(){},dispose(){}}),showWarningMessage(){},showErrorMessage(e){throw Error(e);},createTerminal(o){terminalCalls.push(o);return {show(){},dispose(){stopped++;}};},onDidCloseTerminal(fn){closed=fn;return event();}},
 languages:{createDiagnosticCollection:()=>({dispose(){}}),registerCompletionItemProvider:event,registerHoverProvider:event,registerDefinitionProvider:event},
 commands:{registerCommand(n,f){commands.set(n,f);return event();},executeCommand(){}},
 Uri:{file:fsPath=>({fsPath})},env:{},CompletionItemKind:{},TaskRevealKind:{Always:1},TaskPanelKind:{New:1},
 Task:class{constructor(def,scope,name,source,execution){Object.assign(this,{def,scope,name,source,execution});}},
 ProcessExecution:class{constructor(exe,args,opts){Object.assign(this,{exe,args,opts});}},
 tasks:{executeTask(t){taskCalls.push(t);return t;},onDidStartTask:event,onDidEndTask:event}
};
const original=Module._load;Module._load=function(n,...rest){return n==='vscode'?mock:original.call(this,n,...rest);};
try{require('../vscode-extension/extension').activate({extensionPath:process.cwd(),subscriptions:[]});}finally{Module._load=original;}
(async()=>{
 await commands.get('lumino.run')();
 assert.equal(saveCount,1);assert.equal(terminalCalls.length,1);assert.equal(taskCalls.length,0);assert.equal(terminalCalls[0].cwd,path.dirname(file));
 await commands.get('lumino.stop')();assert.equal(stopped,1);
 folder={uri:{fsPath:path.dirname(file)}};await commands.get('lumino.run')();assert.equal(taskCalls.length,1);assert.deepEqual(taskCalls[0].execution.args,[file]);
 folder=undefined;trust=false;await commands.get('lumino.run')();assert.equal(terminalCalls.length,1);
 trust=true;await commands.get('lumino.repl')();assert.equal(terminalCalls.length,2);
 console.log('Standalone file, workspace tasks, trust, saving, REPL and stop tests passed.');
})().catch(e=>{console.error(e);process.exitCode=1;});
