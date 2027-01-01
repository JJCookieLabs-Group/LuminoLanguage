'use strict';
const assert=require('node:assert/strict');
const path=require('node:path');
const fs=require('node:fs');
const Module=require('node:module');
const language=require('../vscode-extension/language');
const knownTypes='int8 uint8 int16 uint16 int32 uint32 int64 uint64 float32 float64 ptr'.split(' ');
const newHelpers='sizeof alignof min max cast wrap alloc reallocTyped free'.split(' ');
const fixedImport='addm //systcm// as #default#\n#[systcm]#.init()';
const multiImport='addm //Console,systcm// as #default#\n#[Console,systcm]#.init()';
let provider, triggers;
const v={
 workspace:{isTrusted:true,getConfiguration:()=>({get:()=>''})},
 commands:{registerCommand:()=>({})},
 languages:{registerCompletionItemProvider:(selector,p,...args)=>{provider=p;triggers=args;return{};}},
 debug:{registerDebugConfigurationProvider:()=>({}),registerDebugAdapterDescriptorFactory:()=>({})},
 CompletionItem:class{constructor(label,kind){this.label=label;this.kind=kind;}},
 CompletionItemKind:{Keyword:1,TypeParameter:2,Function:3,Module:4},
 Range:class{constructor(a,b,c,d){this.start={line:a,character:b};this.end={line:c,character:d};}}
};
const load=Module._load;
Module._load=function(id,...args){return id==='vscode'?v:load.call(this,id,...args);};
try{require('../vscode-extension/extension').activate({subscriptions:[]});}finally{Module._load=load;}
const {simpleCandidates}=require('../vscode-extension/extension');
let checks=0;
function check(condition,label){assert(condition,label);checks++;}
function has(src,pre,name,kind){return simpleCandidates(src,pre).some(x=>x.name===name&&(!kind||x.kind===kind));}
for(const t of knownTypes){
 check(has('addm //systcm//','var value:(systcm.',t,'TypeParameter'),t+' qualified completion');
 check(has('addm //systcm// as //s//','var value:(s.',t,'TypeParameter'),t+' alias completion');
 check(has(fixedImport,'var value:(',t,'TypeParameter'),t+' default completion');
 check(has(multiImport,'var value:(',t,'TypeParameter'),t+' multiple default completion');
 check(!has('addm //systcm//','var value:(',t),t+' not a global type without default import');
 check(language.hover('addm //systcm//',t,'systcm.'),t+' has docs');
}
for(const name of newHelpers){
 check(has('addm //systcm//','systcm.',name,'Function'),name+' qualified completion');
 check(has(fixedImport,'',name,'Function'),name+' bare completion');
 check(language.hover('',name,'systcm.'),name+' has docs');
}
check(has(multiImport,'','println','Function'),'Console wildcard export');
check(has(multiImport,'Console.','println','Function'),'original namespace');
check(has(multiImport,'#[Console, ','systcm','Module'),'explicit init');
check(!has(multiImport,'','init'),'init not autoimported');
check(!has('^'+fixedImport+'^','', 'uint8'),'comment not wildcard import');
check(!has('"addm //systcm// as #default#"','', 'uint8'),'string not wildcard import');
check(language.defaultMembers('addm //Console,filemgr// as #default#').every(([name])=>name!=='init'),'no init re-export');
check(!has('addm //OS,filemgr// as #default#','', 'mkdir'),'duplicate known export not suggested');
for(const partial of ['', '#', '#d', '#defa']){
 const pre='addm //Console,systcm// as '+partial;
 const result=provider.provideCompletionItems({getText:()=>pre,lineAt:()=>({text:pre})},{line:0,character:pre.length});
 const old=result.find(x=>x.label==='#default#');
 check(!!old&&result.some(x=>x.label==='.'),'contextual import completion');
 const r=old.range;
 check(pre.slice(0,r.start.character)+old.label+pre.slice(r.end.character)==='addm //Console,systcm// as #default#','correct #default# replacement');
}
const dotImport='addm //Console,math// as .';
check(has(dotImport,'.','init','Function'),'dot init');
check(has(dotImport,'.','println','Function'),'dot println');
check(has(dotImport,'.','sqrt','Function'),'dot sqrt');
check(!has(dotImport,'','sqrt'),'no bare dot export');
check(has(dotImport,'math.','sqrt','Function'),'qualified remains');
check(!has('^'+dotImport+'^','.','sqrt'),'comment not dot import');
check(triggers.includes('#'),'hash completion trigger');
check(!has('','var x=','#default#'),'only offered after addm as');
check(!has('','systcm.','println'),'no bogus qualified member');
console.log('VSIX_265_COMPLETION_OK',checks);

// Optional: actual VS Code TextMate engine (dev dependencies only, no VSIX runtime dependencies).
if(process.argv.includes('--textmate'))(async()=>{
 const tm=require('vscode-textmate'),onig=require('vscode-oniguruma');
 const wasm=fs.readFileSync(require.resolve('vscode-oniguruma/release/onig.wasm'));
 await onig.loadWASM(wasm.buffer.slice(wasm.byteOffset,wasm.byteOffset+wasm.byteLength));
 const dir=path.join(__dirname,'../vscode-extension/syntaxes');
 const registry=new tm.Registry({onigLib:Promise.resolve({
  createOnigScanner:patterns=>new onig.OnigScanner(patterns),
  createOnigString:str=>new onig.OnigString(str)}),
  loadGrammar:async scope=>tm.parseRawGrammar(fs.readFileSync(path.join(dir,scope==='source.lumino'?'lumino.tmLanguage.json':'lasm.tmLanguage.json'),'utf8'),scope+'.json')
 });
 const grammar=await registry.loadGrammar('source.lumino');
 function scopeAt(line,needle,scope,offset=0,g=grammar){
  const pos=line.indexOf(needle)+offset;
  check(pos>=0&&g.tokenizeLine(line).tokens.some(t=>t.startIndex<=pos&&pos<t.endIndex&&t.scopes.includes(scope)),line+' -> '+needle+' ('+scope+')');
 }
 for(const type of knownTypes){
  scopeAt('var x:(systcm.'+type+')=0',type,'storage.type.lum');
  scopeAt('var x:('+type+')=0',type,'storage.type.lum');
  scopeAt('var x:(systcm.'+type+')=0','systcm','support.module.lum');
 }
 scopeAt('var p:(systcm.ptr(systcm.int32))=systcm.alloc(systcm.int32,10)','ptr','storage.type.lum');
 scopeAt('addm //Console,systcm// as #default#','#default#','keyword.control.import.default.lum');
 scopeAt('#[Console,systcm]#.init()','#[Console','entity.name.namespace.lum');
 scopeAt('^ addm //systcm// as #default# ^','#default#','comment.block.lum');
 scopeAt('"#default# systcm.uint8"','uint8','string.quoted.double.lum');
 scopeAt('var x:(int)=42','int','storage.type.lum');
 const lasm=await registry.loadGrammar('source.lumino-assembly');
 const tokens=lasm.tokenizeLine('PUSH 42').tokens;
 check(tokens.some(t=>t.scopes[0]==='source.lumino-assembly')&&tokens.length>1,'LASM grammar works');
 scopeAt('IMPORT_DEFAULT Console','IMPORT_DEFAULT','keyword.other.opcode.lma',0,lasm);
 scopeAt('17: IMPORT_DEFAULT systcm','IMPORT_DEFAULT','keyword.other.opcode.lma',0,lasm);
 scopeAt('; IMPORT_DEFAULT math','IMPORT_DEFAULT','comment.line.semicolon.lma',0,lasm);
 scopeAt('CONST "IMPORT_DEFAULT"','IMPORT_DEFAULT','string.quoted.double.lma',0,lasm);
 check(!lasm.tokenizeLine('IMPORT_DEFAULTED systcm').tokens.some(t=>t.scopes.includes('keyword.other.opcode.lma')),'no partial opcode match');
 console.log('VSIX_265_TEXTMATE_OK',checks);
})().catch(err=>{console.error(err);process.exitCode=1;});
