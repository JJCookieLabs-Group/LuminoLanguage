'use strict';
const vscode=require('vscode');
const path=require('node:path');
const {LuminoDebugAdapter,runtimePath}=require('./debug-adapter');
const {options:runTerminalOptions}=require('./standalone');
const {aliases,fixedTypes,defaultMembers,defaultImportPrefix,dotImports,dotMembers}=require('./language');
const {modules,docs}=require('./members.json');
const keywords='addm as from use load var dynamique function class extends self super return if else for while in break continue pass try except finally default switch case raise assert exit enum lambda AND OR NOT TRUE FALSE VOID NULL tmp global const BAND BOR XOR BNOT LSHIFT RSHIFT'.split(' ');
const types='int float string str bool lst dct list dict tuple set complex byte bytes char any'.split(' ');
const names=['Console','math','multitasks','systcm'];
function simpleCandidates(source,prefix){
 if(defaultImportPrefix(prefix))return [{name:'.',kind:'Keyword'},{name:'#default#',kind:'Keyword'}];
 const alias=aliases(source),member=prefix.match(/\b([A-Za-z_]\w*)\.\w*$/);
 if(member){
  const mod=alias[member[1]]||member[1];
  return names.includes(mod)?[...new Set(['init',...(modules[mod]||[])])].map(name=>({name,kind:mod==='systcm'&&fixedTypes.includes(name)?'TypeParameter':'Function',doc:docs[mod+'.'+name]})):[];
 }
 if(/\baddm\s+\/\/\s*(?:[A-Za-z_]\w*\s*,\s*)*\w*$/.test(prefix))
  return names.map(name=>({name,kind:'Module'}));
 if(/#\[\s*(?:[A-Za-z_]\w*\s*,\s*)*\w*$/.test(prefix))return Object.keys(alias).map(name=>({name,kind:'Module'}));
 if(/(?:^|[\s(=,+*\-/:;{])\.\w*$/.test(prefix)&&dotImports(source).length)return [{name:'init',kind:'Function'},...dotMembers(source).map(([name,mod])=>({name,kind:mod==='systcm'&&fixedTypes.includes(name)?'TypeParameter':'Function',doc:docs[mod+'.'+name]}))];
 const bare=defaultMembers(source).filter(([name])=>!keywords.includes(name)&&!types.includes(name)&&!names.includes(name)&&!Object.hasOwn(alias,name));
 return [...keywords.map(name=>({name,kind:'Keyword'})),...types.map(name=>({name,kind:'TypeParameter'})),...names.map(name=>({name,kind:'Module'})),...bare.map(([name,mod])=>({name,kind:mod==='systcm'&&fixedTypes.includes(name)?'TypeParameter':'Function',doc:docs[mod+'.'+name]}))];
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
  vscode.commands.registerCommand('lumino.installWindowsFileIcons',async ()=>{
   if(process.platform!=='win32'||vscode.env.remoteName){
    vscode.window.showInformationMessage('Open a local Windows VS Code window to install desktop file icons.');return;
   }
   if(!vscode.workspace.isTrusted)return;
   const answer=await vscode.window.showInformationMessage('Register Lumino .lmno and .lasm file icons for your Windows user? Existing default apps will be preserved.',{modal:true},'Install icons');
   if(answer!=='Install icons')return;
   try {
    const {installIcons}=require('./windows-icons');
    const result=await installIcons(context.extensionPath,process.execPath);
    const done=result.done.length?'Registered '+result.done.join(', ')+'. ':'';
    const limited=result.limited.length?'Windows may use the existing default-app icon for '+result.limited.join(', ')+'. No default app was changed. ':'';
    vscode.window.showInformationMessage(done+limited+'Refresh Explorer if an old icon is still cached.');
   } catch(error){vscode.window.showErrorMessage('Could not register Lumino file icons: '+error.message);}
  }),
  vscode.commands.registerCommand('lumino.runFile',async ()=>{
   if(!vscode.workspace.isTrusted){vscode.window.showWarningMessage('Trust this workspace before running Lumino.');return;}
   const doc=vscode.window.activeTextEditor?.document;
   if(!doc||!['lumino','lumino-assembly'].includes(doc.languageId)||doc.uri.scheme!=='file'||!['.lmno','.lasm'].includes(path.extname(doc.uri.fsPath).toLowerCase())){
    vscode.window.showErrorMessage('Open a saved .lmno or .lasm file to run Lumino.');return;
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
   const prefix=doc.lineAt(pos.line).text.slice(0,pos.character);
   return simpleCandidates(doc.getText(),prefix).map(x=>{
    const item=new vscode.CompletionItem(x.name,vscode.CompletionItemKind[x.kind]);
    if(x.doc)item.detail=x.doc;
    if(x.name==='#default#'||x.name==='.'){
     const partial=prefix.match(/#\w*$|\.$/)?.[0]||'';
     item.range=new vscode.Range(pos.line,pos.character-partial.length,pos.line,pos.character);
    }
    return item;
   });
  }},'.','/','#'),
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
