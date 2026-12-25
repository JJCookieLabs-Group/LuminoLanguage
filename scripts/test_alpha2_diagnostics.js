'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs'),os=require('node:os'),path=require('node:path');
const cp=require('node:child_process'),Module=require('node:module');
const {EventEmitter}=require('node:events');
const E=require('../vscode-extension/diagnostics');

const text='Console.println("é🙂"); @';
const col=Buffer.byteLength(text.slice(0,text.indexOf('@')),'utf8')+1;
let d=E.parse(`LuminoError: line 1: unexpected character @ [byte-column ${col}, byte-length 1]\n`,text);
assert.equal(d.precision,'token');assert.equal(text.slice(d.start,d.end),'@');
d=E.parse('LuminoError: line 2: expected ), got <EOF> [byte-column 1, byte-length 0]','x\n');
assert.deepEqual([d.line,d.start,d.end],[1,0,0]);assert.match(d.hint,/open/);
d=E.parse('LuminoError: line 1: unexpected character @','x @ @');
assert.equal(d.precision,'line');
d=E.parse('LuminoError: line 2: expected ;, got return','x\nfunction f() return');
assert.equal(d.precision,'inferred');assert.match(d.hint,/return:\(int\)/);
d=E.parse('LuminoError: Parser nesting limit exceeded','a\nb');
assert.equal(d.precision,'none');assert.match(E.displayMessage(d),/No source position reported/);
d=E.parse('LuminoError: line 999: bad','a');
assert.equal(d.precision,'none');assert.equal(d.line,0);
d=E.parse('LuminoError: line 1: bad [byte-column 2, byte-length 1]','🙂x');
assert.equal(d.precision,'line'); // offset inside emoji is invalid
d=E.parse('LuminoError: line 1: unknown type long [byte-column 8, byte-length 4]','var x:(long)=0');
assert.equal(d.fix,'int');assert.equal(d.precision,'token');
d=E.parse('LuminoError: line 1: unknown type long [byte-column 1, byte-length 4]','var x:(long)=0');
assert.equal(d.fix,null);
assert.equal(E.byteIndex('é🙂x',6),3);
assert.equal(E.byteIndex('é🙂x',3),null);

// Optional full native runtime integration on GitHub runners. Local test
// can also accept a standalone parser harness for the exact parser source.
if(process.argv[2]){
 const exe=path.resolve(process.argv[2]),dir=fs.mkdtempSync(path.join(os.tmpdir(),'lumino-diag-native-'));
 const env={...process.env,LUMINO_LEGACY:'0'};
 function run(source,token,line,expected){
  const filename=path.join(dir,'source.lmno');fs.writeFileSync(filename,source,'utf8');
  const r=cp.spawnSync(exe,['check',filename],{encoding:'utf8',env,timeout:15000});
  if(!expected){assert.equal(r.status,0,r.error||r.stderr);return;}
  assert.equal(r.status,1,r.error||r.stderr);assert.match(r.stderr,expected);
  const found=E.parse(r.stderr,source);
  assert.equal(found.precision,'token',r.stderr);assert.equal(found.line,line);
  assert.equal(source.split(/\r?\n/)[line].slice(found.start,found.end),token,r.stderr);
 }
 try{
  run('function f(x:(int); return:(int)):{return x+1}\nassert(f(1)==2)',null,null,null);
  run('addm //Console//\nConsole.println("é🙂"); @','@',1,/unexpected character/);
  run('var return:(int)=1','return',0,/reserved identifier/);
  run('var i:(long)=1','long',0,/unknown type/);
  run('addm //Console,\n math time//','time',1,/expected comma in module list|expected/);
  run('var s:(string)="é\\f{1+@}"','@',0,/unexpected character/);
  run('var s:(string)="é\\f{1+\n @}"','@',1,/unexpected character/);
  run('var x:(int)=1\n"oops','"',1,/unterminated string/);
  run('var x:(int)=1\n^unclosed','^',1,/unterminated comment/);
  console.log('Native lexer/parser diagnostic ranges passed.');
 }finally{fs.rmSync(dir,{recursive:true,force:true});}
}

// Drive the real VS Code extension through an API mock to exercise asynchronous
// checks. In particular, cancel a request before its temporary directory exists.
const hooks={},commands=new Map(),published=new Map(),messages=[],children=[];
let provider,source='var i:(long)=1',version=1,closed=false,checkOnType=false,trust=true;
const file=path.resolve('diagnostics-test.lmno');
const uri={scheme:'file',fsPath:file,toString:()=>file};
const doc={languageId:'lumino',uri,get version(){return version;},get isClosed(){return closed;},get lineCount(){return source.split('\n').length;},
 getText(r){return r?source.split('\n')[r.start.line].slice(r.start.character,r.end.character):source;}};
function event(name){return fn=>{hooks[name]=fn;return {dispose(){}};};}
function disposable(){return {dispose(){}};}
class Range{constructor(line,start,last,end){this.start={line,character:start};this.end={line:last,character:end};}}
class Diagnostic{constructor(range,message,severity){Object.assign(this,{range,message,severity});}}
const mock={
 workspace:{get isTrusted(){return trust;},getConfiguration:()=>({get:(k,d)=>k==='checkOnType'?checkOnType:k==='autoAddToPath'?false:d}),
 textDocuments:[],getWorkspaceFolder:()=>undefined,
 onDidOpenTextDocument:event('open'),onDidChangeTextDocument:event('change'),onDidSaveTextDocument:event('save'),onDidCloseTextDocument:event('close'),onDidGrantWorkspaceTrust:event('trust'),onDidChangeConfiguration:event('config')},
 window:{activeTextEditor:{document:doc},createOutputChannel:()=>({appendLine(){},dispose(){}}),showErrorMessage:m=>messages.push(m),
 showWarningMessage:m=>messages.push(m),showInformationMessage:m=>messages.push(m),onDidCloseTerminal:disposable},
 languages:{createDiagnosticCollection:()=>({set(u,v){published.set(u.toString(),v);},delete(u){published.delete(u.toString());},clear(){published.clear();},dispose(){}}),
 registerCompletionItemProvider:disposable,registerHoverProvider:disposable,registerDefinitionProvider:disposable,
 registerCodeActionsProvider(sel,p){provider=p;return disposable();}},
 commands:{registerCommand(n,f){commands.set(n,f);return disposable();},executeCommand(){}},
 tasks:{onDidStartTask:disposable,onDidEndTask:disposable},CompletionItemKind:{},env:{},Range,Diagnostic,DiagnosticSeverity:{Error:0},
 CodeAction:class{constructor(title,kind){this.title=title;this.kind=kind;}},CodeActionKind:{QuickFix:'quickfix'},
 WorkspaceEdit:class{replace(uri,range,text){Object.assign(this,{uri,range,text});}}
};
const origLoad=Module._load,origSpawn=cp.spawn,origMkdtemp=fs.promises.mkdtemp;
cp.spawn=(exe,args,opts)=>{
 const child=new EventEmitter();child.stdout=new EventEmitter();child.stderr=new EventEmitter();child.killed=false;
 child.kill=()=>{child.killed=true;};child.opts=opts;children.push(child);return child;
};
const context={extensionPath:process.cwd(),subscriptions:[]};
Module._load=function(n,...other){return n==='vscode'?mock:origLoad.call(this,n,...other);};
try{require('../vscode-extension/extension').activate(context);}finally{Module._load=origLoad;}
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
async function waitFor(n){for(let i=0;i<200&&children.length<n;i++)await sleep(5);assert.equal(children.length,n);}
function finish(child,stderr,code=1){
 const bytes=Buffer.from(stderr,'utf8');const middle=Math.floor(bytes.length/2);
 child.stderr.emit('data',bytes.subarray(0,middle));child.stderr.emit('data',bytes.subarray(middle));child.emit('close',code);
}
(async()=>{
 // mkdtemp in old request is delayed before it owns any child.
 let release;
 fs.promises.mkdtemp=(...args)=>new Promise(resolve=>{release=()=>resolve(origMkdtemp.call(fs.promises,...args));});
 const old=commands.get('lumino.check')();
 assert(release);
 fs.promises.mkdtemp=origMkdtemp;
 const current=commands.get('lumino.check')();await waitFor(1);
 finish(children[0],'LuminoError: line 1: unknown type long [byte-column 8, byte-length 4]\n');
 await current;
 const result=published.get(file)[0];assert.match(result.message,/Use int/);
 assert.equal(provider.provideCodeActions(doc,undefined,{diagnostics:[result]})[0].edit.text,'int');
 release();await old;assert.equal(children.length,1);assert.equal(published.get(file)[0],result);
 // An edit cancels running checker even with check-on-type disabled, then
 // old child completes late and cannot overwrite a newer manual check.
 const stale=commands.get('lumino.check')();await waitFor(2);
 source='Console.println("é🙂"); @';version++;hooks.change({document:doc});assert(children[1].killed);assert(!published.has(file));
 const latest=commands.get('lumino.check')();await waitFor(3);
 finish(children[1],'LuminoError: line 1: old failure\n');await stale;
 assert(!published.has(file));
 const c=Buffer.byteLength(source.slice(0,source.indexOf('@')),'utf8')+1;
 finish(children[2],`LuminoError: line 1: unexpected character @ [byte-column ${c}, byte-length 1]\n`);await latest;
 assert.equal(doc.getText(published.get(file)[0].range),'@');
 assert.equal(provider.provideCodeActions(doc,undefined,{diagnostics:[result]}).length,0);
 // Typing rapidly creates just one debounced child; closing invalidates it.
 checkOnType=true;version++;hooks.change({document:doc});await sleep(30);version++;hooks.change({document:doc});await waitFor(4);
 closed=true;hooks.close(doc);assert(children[3].killed);
 finish(children[3],'LuminoError: line 1: stale closed\n');await sleep(40);assert(!published.has(file));
 assert(children.every(c=>!fs.existsSync(c.opts.cwd)),'temporary directory leaked');
 console.log('VS Code diagnostic parser, quick fixes, cancellation, stale checks and debounce passed.');
})().catch(e=>{console.error(e);process.exitCode=1;}).finally(()=>{
 fs.promises.mkdtemp=origMkdtemp;cp.spawn=origSpawn;
 for(const d of context.subscriptions.reverse())d.dispose?.();
});
