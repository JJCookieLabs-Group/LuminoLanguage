'use strict';
const vscode=require('vscode');
const fs=require('node:fs');
const path=require('node:path');
const os=require('node:os');
const cp=require('node:child_process');
const D=require('./devtools');
const E=require('./diagnostics');
const L=require('./language');
const P=require('./terminal-path');
const S=require('./standalone');
function activate(context){
 const root=context.extensionPath, config=()=>vscode.workspace.getConfiguration('lumino');
 const output=vscode.window.createOutputChannel('Lumino'), problems=vscode.languages.createDiagnosticCollection('lumino');
 const jobs=new Set(), terminals=new Set(), timers=new Map(), checks=new Map();
 const valid=d=>d?.languageId==='lumino'&&d.uri.scheme==='file';
 const trusted=()=>{if(vscode.workspace.isTrusted)return true;vscode.window.showWarningMessage('Trust this workspace before using Lumino execution or LPM.');return false;};
 const editor=()=>vscode.window.activeTextEditor?.document;
 const base=()=>editor()?.uri.scheme==='file'?path.dirname(editor().uri.fsPath):vscode.workspace.workspaceFolders?.[0]?.uri.fsPath||os.homedir();
 const tool=k=>D.runtimePath(root,k,config().get(k==='lumino'?'executablePath':'lpmPath',''));
 const command=(name,fn)=>vscode.commands.registerCommand('lumino.'+name,async(...args)=>{try{return await fn(...args);}catch(e){output.appendLine(String(e));vscode.window.showErrorMessage('Lumino: '+e.message);}});
 function running(){vscode.commands.executeCommand('setContext','lumino.running',jobs.size+terminals.size>0);}
 function stop(){for(const t of jobs)t.terminate();for(const t of terminals)t.dispose();terminals.clear();running();}
 function task(name,exe,args,cwd){
  if(!trusted())return;
  const folder=vscode.workspace.getWorkspaceFolder(vscode.Uri.file(cwd));
  if(!folder){
   const t=vscode.window.createTerminal(S.options(name,exe,args,cwd));
   terminals.add(t);running();t.show();return t;
  }
  const t=new vscode.Task({type:'lumino',operation:name},folder,name,'Lumino',new vscode.ProcessExecution(exe,args,{cwd}),[]);
  t.presentationOptions={reveal:vscode.TaskRevealKind.Always,panel:vscode.TaskPanelKind.New,focus:true,showReuseMessage:false};
  return vscode.tasks.executeTask(t);
 }
 async function run(repl=false){if(!trusted())return;const doc=editor();if(!repl&&!valid(doc))return vscode.window.showWarningMessage('Open a .lmno file.');if(!repl&&doc.isDirty&&!await doc.save())return;return task(repl?'Console':'Run '+path.basename(doc.uri.fsPath),tool('lumino'),repl?[]:[doc.uri.fsPath],base());}
 // A request owns its cancellation identity before any asynchronous filesystem
 // operation. New edits, manual checks, close and configuration changes
 // invalidate that identity. A stale child process can never publish a result.
 const diagnosticVersions=new Map();
 function clearProblem(doc){diagnosticVersions.delete(doc.uri.toString());problems.delete(doc.uri);}
 function cancel(k){clearTimeout(timers.get(k));timers.delete(k);const old=checks.get(k);if(old){checks.delete(k);old.cancelled=true;if(old.proc)old.proc.kill();}}
 async function check(doc,manual=false){
  if(!valid(doc)||!vscode.workspace.isTrusted)return;
  const key=doc.uri.toString();cancel(key);clearProblem(doc);
  const ver=doc.version,source=doc.getText();
  if(Buffer.byteLength(source,'utf8')>1024*1024){if(manual)vscode.window.showWarningMessage('Lumino: file exceeds the 1 MiB syntax-check limit.');return;}
  const entry={cancelled:false,proc:null};checks.set(key,entry);
  const current=()=>checks.get(key)===entry&&!entry.cancelled&&!doc.isClosed&&doc.version===ver&&vscode.workspace.isTrusted;
  let temp;
  try{
   temp=await fs.promises.mkdtemp(path.join(os.tmpdir(),'lumino-check-'));
   if(!current())return;
   const file=path.join(temp,'check.lmno');
   await fs.promises.writeFile(file,source,'utf8');
   if(!current())return;
   const proc=cp.spawn(tool('lumino'),['check',file],{cwd:temp,windowsHide:true,stdio:['ignore','pipe','pipe'],shell:false});
   entry.proc=proc;
   let failed=false,timed=false,size=0;const stderr=[],stdout=[];
   const timer=setTimeout(()=>{timed=true;proc.kill();},8000);
   const data=(isErr,chunk)=>{
    if(entry.cancelled||timed)return;
    const bytes=Buffer.isBuffer(chunk)?chunk:Buffer.from(chunk);
    size+=bytes.length;
    if(size>100000){timed=true;proc.kill();return;}
    (isErr?stderr:stdout).push(bytes);
   };
   const code=await new Promise(resolve=>{
    proc.stdout.on('data',c=>data(false,c));proc.stderr.on('data',c=>data(true,c));
    proc.on('error',e=>{failed=true;if(current())output.appendLine(String(e));});
    proc.on('close',code=>{clearTimeout(timer);resolve(code);});
   });
   if(!current())return;
   const errorText=Buffer.concat(stderr).toString('utf8');
   if(failed||timed||(!/^LuminoError:/m.test(errorText)&&code!==0)){
    clearProblem(doc);if(manual)vscode.window.showErrorMessage('Native checker unavailable or timed out. Check executable path.');return;
   }
   if(code===0){clearProblem(doc);if(manual)vscode.window.showInformationMessage('Lumino: Syntax OK');return;}
   const e=E.parse(errorText,source);
   const range=new vscode.Range(e.line,e.start,e.line,e.end);
   const d=new vscode.Diagnostic(range,E.displayMessage(e),vscode.DiagnosticSeverity.Error);
   d.source='Lumino';
   if(e.fix)d.code='lumino.replace-type.'+e.fix;
   diagnosticVersions.set(key,ver);
   problems.set(doc.uri,[d]);if(manual)vscode.window.showWarningMessage('Lumino: syntax error — see Problems.');
  }finally{
   if(checks.get(key)===entry)checks.delete(key);
   if(temp)await fs.promises.rm(temp,{recursive:true,force:true}).catch(()=>{});
  }
 }
 function schedule(doc,changed=false){
  if(!valid(doc))return;
  const k=doc.uri.toString();
  if(changed){cancel(k);clearProblem(doc);}
  if(!vscode.workspace.isTrusted||!config().get('checkOnType',true))return;
  cancel(k);
  timers.set(k,setTimeout(()=>{timers.delete(k);check(doc).catch(e=>output.appendLine(String(e)));},600));
 }
 function quickFixes(doc,ctx){
  if(!vscode.workspace.isTrusted||diagnosticVersions.get(doc.uri.toString())!==doc.version)return [];
  const fixes=[];
  for(const d of ctx.diagnostics){
   if(d.source!=='Lumino')continue;
   const types={'lumino.replace-type.lst':['list','lst'],'lumino.replace-type.int':['long','int']};
   const pair=typeof d.code==='string'&&Object.prototype.hasOwnProperty.call(types,d.code)?types[d.code]:null;
   if(!pair||doc.getText(d.range)!==pair[0])continue;
   const action=new vscode.CodeAction('Replace '+pair[0]+' with '+pair[1],vscode.CodeActionKind.QuickFix);
   action.diagnostics=[d];action.isPreferred=true;action.edit=new vscode.WorkspaceEdit();
   action.edit.replace(doc.uri,d.range,pair[1]);fixes.push(action);
  }
  return fixes;
 }
 async function chooseFolder(title){const r=await vscode.window.showOpenDialog({canSelectFiles:false,canSelectFolders:true,canSelectMany:false,defaultUri:vscode.Uri.file(base()),openLabel:title});return r?.[0]?.fsPath;}
 async function projectDir(){let d=base();const boundary=vscode.workspace.getWorkspaceFolder(vscode.Uri.file(d))?.uri.fsPath||d;while(true){if(fs.existsSync(path.join(d,'package.json'))){try{D.manifest(d);return d;}catch{}}if(d===boundary||d===path.dirname(d))break;d=path.dirname(d);}return chooseFolder('Select Lumino package folder');}
 async function newModule(native){if(!trusted())return;const name=await vscode.window.showInputBox({title:native?'New C++ native module':'New Lumino source module',prompt:'Package name, e.g. lumTools',validateInput:s=>D.validName(s)?null:'Use 1–64 ASCII letters, digits or underscores, starting with a letter; no standard module names.'});if(!name)return;const dest=await chooseFolder('Select parent folder');if(!dest)return;const folder=D.scaffold(dest,name,native,'1.0.0',path.join(root,'sdk'));const answer=await vscode.window.showInformationMessage('Created '+name,'Open folder');if(answer==='Open folder')await vscode.commands.executeCommand('vscode.openFolder',vscode.Uri.file(folder),{forceNewWindow:true});else await vscode.window.showTextDocument(await vscode.workspace.openTextDocument(path.join(folder,name+(native?'.cpp':'.lmno'))));}
 async function build(native){if(!trusted())return;const dir=await projectDir();if(!dir)return;const m=D.manifest(dir);if(!await vscode.workspace.saveAll(false))return;if(native){if(m.format!=='lmpkg-2')throw Error('Native build needs lmpkg-2');const configured=config().get('compilerPath','');const defaultGcc='C:\\msys64\\ucrt64\\bin\\g++.exe';const compiler=configured||(process.platform==='win32'&&fs.existsSync(defaultGcc)?defaultGcc:'g++');const args=D.nativeBuildArgs(dir,m);if(process.platform==='win32'&&process.arch==='x64'&&!config().get('executablePath')&&!config().get('lpmPath')){args.unshift('-DLUMINO_VERIFY_BUNDLED_ABI=1');}return task('Compile '+m.name,compiler,args,dir);}return task('Build '+m.name,tool('lpm'),['build'],dir);}
 async function lpmInput(op){if(!trusted())return;const required=['install','uninstall','update','info'].includes(op);const v=await vscode.window.showInputBox({title:'LPM '+op,prompt:op==='install'?'Package name or name@version':op==='update'?'Package name or --all':op==='search'?'Search term (empty = all)':op==='verify'?'Package name (empty = all)':'Package name',validateInput:s=>{if(!s&&!required)return null;if(op==='search')return /^[A-Za-z0-9_]*$/.test(s)?null:'Enter a package name fragment';if(op==='update'&&s==='--all')return null;return (op==='install'?D.packageSpec(s):/^[A-Za-z][A-Za-z0-9_]{0,63}$/.test(s))?null:'Invalid package name';}});if(v===undefined)return;
  if(['install','update','uninstall'].includes(op)){const ok=await vscode.window.showWarningMessage('LPM '+op+' '+v+'? Packages may contain native code running with your permissions.',{modal:true},'Continue');if(ok!=='Continue')return;}
  return task('LPM '+op,tool('lpm'),[op,...(v?[v]:[])],base());}
 async function installLocal(bundled=false){if(!trusted())return;let file;if(bundled){file=path.join(root,'runtime','windows-x64','packages','lumWebsite-1.0.0-windows-x64.lmpkg');if(process.platform!=='win32'||process.arch!=='x64')throw Error('Bundled package is Windows x64 only');}else{const r=await vscode.window.showOpenDialog({canSelectMany:false,filters:{'Lumino package':['lmpkg']},defaultUri:vscode.Uri.file(base()),openLabel:'Install package'});file=r?.[0]?.fsPath;}if(!file)return;const ok=await vscode.window.showWarningMessage('Install '+path.basename(file)+'? Local packages are not authenticated by the registry. Native code runs with your permissions.',{modal:true},'Install');if(ok==='Install')return task('Install local package',tool('lpm'),['install',file],path.dirname(file));}
 async function docs(){const options=['SYNTAX_260.md','CONSOLE.md','MULTITASKS.md','LANGUAGE.md','OS.md','LPM.md','NATIVE-SDK.md','WEBSITE.md','API.md','FILEMGR.md','SMANIP.md','RESCON.md'];const f=await vscode.window.showQuickPick(options,{title:'Lumino 2.6.0-alpha2 documentation'});if(f)await vscode.window.showTextDocument(await vscode.workspace.openTextDocument(path.join(root,'docs',f)));}
 function local(doc){try{return D.discover(path.dirname(doc.uri.fsPath),D.packageHome());}catch{return {};}}
 let pathJob;
 function canConfigurePath(){return process.platform==='win32'&&process.arch==='x64'&&!vscode.env.remoteName;}
 async function configurePath(remove=false,manual=false){
  if(!canConfigurePath()){if(manual)vscode.window.showWarningMessage('Lumino PATH setup is available on local Windows x64 only.');return;}
  if(!trusted())return;
  if(pathJob)await pathJob.catch(()=>{});
  pathJob=(async()=>{
   if(remove)await config().update('autoAddToPath',false,vscode.ConfigurationTarget.Global);
   else if(manual)await config().update('autoAddToPath',true,vscode.ConfigurationTarget.Global);
   const result=await P.update(root,remove);
   if(result.warning)output.appendLine(result.warning);
   if(remove)context.environmentVariableCollection.delete('PATH');
   else {context.environmentVariableCollection.persistent=false;context.environmentVariableCollection.prepend('PATH',result.target+path.delimiter);}
   output.appendLine('User PATH '+(result.changed?'updated':'already configured')+(remove?' (managed entry removed)':' for '+result.target));
   if(manual||result.changed)vscode.window.showInformationMessage(remove?'Lumino: managed PATH entry removed. Reopen terminals.':'Lumino and LPM are available in your user PATH. Reopen PowerShell/CMD (and restart VS Code if needed).');
  })();
  try{await pathJob;}finally{pathJob=undefined;}
 }
 function autoPath(){if(canConfigurePath()&&vscode.workspace.isTrusted&&config().get('autoAddToPath',true))configurePath().catch(e=>{output.appendLine('Automatic PATH setup: '+e.message);vscode.window.showWarningMessage('Lumino: could not configure PATH. Run Lumino: Add Bundled Runtime to PATH for details.');});}
 const selector={language:'lumino',scheme:'file'},kind={keyword:vscode.CompletionItemKind.Keyword,module:vscode.CompletionItemKind.Module,member:vscode.CompletionItemKind.Function,variable:vscode.CompletionItemKind.Variable};
 context.subscriptions.push(output,problems,
  command('addToPath',()=>configurePath(false,true)),command('removeFromPath',()=>configurePath(true,true)),
  command('run',()=>run()),command('repl',()=>run(true)),command('check',()=>{if(trusted()&&valid(editor()))return check(editor(),true);}),command('stop',stop),
  command('configure',()=>vscode.commands.executeCommand('workbench.action.openSettings','@ext:jjcookielabs.lumino-syntax')),
  command('installRuntime',()=>{if(trusted())return task('Runtime version',tool('lumino'),['--version'],base());}),command('docs',docs),command('benchmark',()=>{if(trusted())return task('Lumino benchmark',tool('lumino'),['--benchmark'],base());}),command('version',()=>{if(trusted())return task('Runtime version',tool('lumino'),['--version'],base());}),
  command('newModule',()=>newModule(false)),command('newNativeModule',()=>newModule(true)),command('buildPackage',()=>build(false)),command('buildNative',()=>build(true)),command('installLocal',()=>installLocal()),command('installWebsite',()=>task('Install lumWebsite',tool('lpm'),['install','lumWebsite'],base())),
  command('lpmList',()=>task('LPM list',tool('lpm'),['list'],base())),...['install','uninstall','update','info','search','verify'].map(op=>command('lpm'+op[0].toUpperCase()+op.slice(1),()=>lpmInput(op))),
  command('packages',async()=>{if(!trusted())return;const exe=tool('lpm'), candidate=path.join(path.dirname(exe),'packages');const p=process.env.LUMINO_HOME?path.join(D.packageHome(),'packages'):fs.existsSync(path.join(candidate,'int'))?candidate:path.join(D.packageHome(),'packages');await fs.promises.mkdir(p,{recursive:true});return vscode.env.openExternal(vscode.Uri.file(p));}),
  command('sdk',()=>vscode.env.openExternal(vscode.Uri.file(path.join(root,'sdk')))),
  vscode.tasks.onDidStartTask(e=>{if(e.execution.task.definition.type==='lumino'){jobs.add(e.execution);running();}}),vscode.tasks.onDidEndTask(e=>{jobs.delete(e.execution);running();}),vscode.window.onDidCloseTerminal(t=>{if(terminals.delete(t))running();}),
  vscode.languages.registerCompletionItemProvider(selector,{provideCompletionItems(doc,pos){return L.candidates(doc.getText(),doc.lineAt(pos.line).text.slice(0,pos.character),local(doc)).map(x=>{const i=new vscode.CompletionItem(x.name,kind[x.kind]);i.documentation=x.doc;return i;});}},'.','/','#','"'),
  vscode.languages.registerHoverProvider(selector,{provideHover(doc,pos){const r=doc.getWordRangeAtPosition(pos);if(!r)return;const t=L.hover(doc.getText(),doc.getText(r),doc.lineAt(pos.line).text.slice(0,r.start.character));if(t)return new vscode.Hover(t,r);}}),
  vscode.languages.registerDefinitionProvider(selector,{provideDefinition(doc,pos){const r=doc.getWordRangeAtPosition(pos);if(!r)return;const n=doc.getText(r),m=local(doc)[n];if(m?.file&&/\/\/|#/.test(doc.lineAt(pos.line).text))return new vscode.Location(vscode.Uri.file(m.file),new vscode.Position(0,0));}}),
  vscode.workspace.onDidOpenTextDocument(d=>schedule(d)),vscode.workspace.onDidChangeTextDocument(e=>schedule(e.document,true)),vscode.workspace.onDidSaveTextDocument(d=>schedule(d)),vscode.workspace.onDidCloseTextDocument(d=>{cancel(d.uri.toString());clearProblem(d);}),vscode.workspace.onDidGrantWorkspaceTrust(()=>{vscode.workspace.textDocuments.forEach(d=>schedule(d));autoPath();}),vscode.workspace.onDidChangeConfiguration(e=>{if(e.affectsConfiguration('lumino')){for(const k of [...timers.keys(),...checks.keys()])cancel(k);problems.clear();diagnosticVersions.clear();vscode.workspace.textDocuments.forEach(d=>schedule(d));}}),{dispose(){for(const k of [...timers.keys(),...checks.keys()])cancel(k);stop();}});
 if(vscode.languages.registerCodeActionsProvider)context.subscriptions.push(
  vscode.languages.registerCodeActionsProvider(selector,{provideCodeActions(doc,range,ctx){return quickFixes(doc,ctx);}},
   {providedCodeActionKinds:[vscode.CodeActionKind.QuickFix]})
 );
 vscode.workspace.textDocuments.forEach(d=>schedule(d));
 autoPath();
}
module.exports={activate};
