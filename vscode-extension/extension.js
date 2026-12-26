'use strict';
const vscode=require('vscode');
const path=require('node:path');
const {LuminoDebugAdapter,runtimePath}=require('./debug-adapter');
const {options:runTerminalOptions}=require('./standalone');
const {aliases}=require('./language');
const {modules}=require('./members.json');
const keywords='addm as from use load var dynamique function class extends self super return if else for while in break continue pass try except finally default switch case raise assert exit enum lambda AND OR NOT TRUE FALSE VOID NULL tmp global const BAND BOR XOR BNOT LSHIFT RSHIFT'.split(' ');
const types='int float string str bool lst dct list dict tuple set complex byte bytes char any'.split(' ');
const names=['Console','math','multitasks','systcm'];
function simpleCandidates(source,prefix){
 const alias=aliases(source),member=prefix.match(/\b([A-Za-z_]\w*)\.\w*$/);
 if(member){
  const mod=alias[member[1]]||member[1];
  return names.includes(mod)?[...new Set(['init',...(modules[mod]||[])])].map(name=>({name,kind:'Function'})):[];
 }
 if(/\baddm\s+\/\/\s*(?:[A-Za-z_]\w*\s*,\s*)*\w*$/.test(prefix))
  return names.map(name=>({name,kind:'Module'}));
 return [...keywords.map(name=>({name,kind:'Keyword'})),...types.map(name=>({name,kind:'TypeParameter'})),...names.map(name=>({name,kind:'Module'}))];
}
class InlineAdapter {
 constructor(executable){
  this.emitter=new vscode.EventEmitter();this.onDidSendMessage=this.emitter.event;
  this.adapter=new LuminoDebugAdapter(message=>this.emitter.fire(message),{executable,trusted:()=>vscode.workspace.isTrusted});
 }
 handleMessage(message){this.adapter.handleMessage(message);}
 dispose(){this.adapter.dispose();this.emitter.dispose();}
}
function activate(context){
 const selector={language:'lumino',scheme:'file'};
 const config=()=>vscode.workspace.getConfiguration('lumino');
 context.subscriptions.push(
  vscode.commands.registerCommand('lumino.runFile',async ()=>{
   if(!vscode.workspace.isTrusted){vscode.window.showWarningMessage('Trust this workspace before running Lumino.');return;}
   const doc=vscode.window.activeTextEditor?.document;
   if(!doc||doc.languageId!=='lumino'||doc.uri.scheme!=='file'||path.extname(doc.uri.fsPath).toLowerCase()!=='.lmno'){
    vscode.window.showErrorMessage('Open a saved .lmno file to run Lumino.');return;
   }
   try{
    if(doc.isDirty&&!await doc.save())return;
    if(!vscode.workspace.isTrusted)return;
    const program=doc.uri.fsPath;
    const executable=runtimePath(config().get('executablePath',''));
    const terminal=vscode.window.createTerminal(runTerminalOptions('Run '+path.basename(program),executable,[program],path.dirname(program)));
    terminal.show(false);
   }catch(error){vscode.window.showErrorMessage('Could not run Lumino: '+error.message);}
  }),
  vscode.languages.registerCompletionItemProvider(selector,{provideCompletionItems(doc,pos){
   return simpleCandidates(doc.getText(),doc.lineAt(pos.line).text.slice(0,pos.character)).map(x=>new vscode.CompletionItem(x.name,vscode.CompletionItemKind[x.kind]));
  }},'.','/'),
  vscode.debug.registerDebugConfigurationProvider('lumino',{
   resolveDebugConfiguration(folder,configuration){
    if(!vscode.workspace.isTrusted){vscode.window.showWarningMessage('Trust this workspace before debugging Lumino.');return undefined;}
    const doc=vscode.window.activeTextEditor?.document;
    const c={...configuration};
    if(!c.type&&!c.request&&!c.program){c.type='lumino';c.request='launch';c.name='Debug current Lumino file';}
    if(!c.program&&doc?.languageId==='lumino'&&doc.uri.scheme==='file')c.program=doc.uri.fsPath;
    if(!c.program){vscode.window.showErrorMessage('Open a .lmno file or specify a program in launch.json.');return undefined;}
    return c;
   },
   async resolveDebugConfigurationWithSubstitutedVariables(folder,configuration){
    if(!vscode.workspace.isTrusted)return undefined;
    if(typeof configuration.program!=='string'||path.extname(configuration.program).toLowerCase()!=='.lmno'){
     vscode.window.showErrorMessage('Lumino debugger requires a .lmno program.');return undefined;}
    const doc=vscode.workspace.textDocuments.find(d=>d.uri.scheme==='file'&&path.resolve(d.uri.fsPath)===path.resolve(configuration.program));
    if(doc?.isDirty&&!await doc.save())return undefined;
    return configuration;
   }
  }),
  vscode.debug.registerDebugAdapterDescriptorFactory('lumino',{
   createDebugAdapterDescriptor(session){
    if(!vscode.workspace.isTrusted)throw Error('Trust this workspace before debugging Lumino.');
    return new vscode.DebugAdapterInlineImplementation(new InlineAdapter(config().get('executablePath','')));
   }
  })
 );
}
module.exports={activate,simpleCandidates};
