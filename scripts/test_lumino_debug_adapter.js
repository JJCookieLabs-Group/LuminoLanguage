'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs'),os=require('node:os'),path=require('node:path');
const cp=require('node:child_process'),{EventEmitter}=require('node:events');
const {LuminoDebugAdapter,FrameReader,frame,runtimePath}=require('../vscode-extension/debug-adapter');
const dir=fs.mkdtempSync(path.join(os.tmpdir(),'lumino-debug-'));
const program=path.join(dir,"source & 中文.lmno");
fs.writeFileSync(program,[
 'addm //Console//',
 'Console.init()',
 'function add(x:(int); return:(int)):{',
 '    return x+1',
 '}',
 'var a:(int)=41',
 'var b:(int)=add(a)',
 'Console.println(b)'
].join('\n')+'\n','utf8');
const received=[];
const reader=new FrameReader(x=>received.push(x));
const f=Buffer.concat([frame({type:'request',value:'é🙂'}),frame({type:'event',value:1})]);
for(let i=0;i<f.length;i+=3)reader.push(f.subarray(i,i+3));
assert.deepEqual(received,[{type:'request',value:'é🙂'},{type:'event',value:1}]);
assert.throws(()=>new FrameReader(()=>{}).push(Buffer.from('Content-Length: 99999999\r\n\r\n')),/invalid/);
assert.equal(runtimePath('', 'win32'),'lumino.exe');assert.equal(runtimePath('my binary','linux'),'my binary');
function mockTests(){
 const messages=[],commands=[];let child,kills=0,id=1;
 const adapter=new LuminoDebugAdapter(m=>messages.push(m),{
  executable:'installed lumino',
  spawn(exe,args,opts){
   assert.equal(exe,'installed lumino');assert.deepEqual(args,['--debug',program]);
   assert.equal(opts.shell,false);assert.equal(opts.cwd,dir);
   child=new EventEmitter();child.stderr=new EventEmitter();child.stdout=new EventEmitter();
   child.stdin=new EventEmitter();child.stdin.writable=true;child.stdin.write=line=>commands.push(line);
   child.kill=()=>{kills++;child.emit('close',1);};return child;
  }
 });
 const request=(command,args={})=>{const seq=id++;adapter.handleMessage({type:'request',seq,command,arguments:args});return seq;};
 const response=seq=>messages.find(x=>x.type==='response'&&x.request_seq===seq);
 const nativeEvent=x=>{const buf=Buffer.from('LUMINO_DEBUG '+JSON.stringify(x)+'\n');child.stderr.emit('data',buf.subarray(0,7));child.stderr.emit('data',buf.subarray(7));};
 assert(response(request('initialize')).body.supportsConfigurationDoneRequest);
 const launch=request('launch',{program,stopOnEntry:true});
 assert.equal(response(launch),undefined);
 nativeEvent({event:'ready',version:1});assert(response(launch).success);
 const bp1=request('setBreakpoints',{source:{path:program},breakpoints:[{line:7},{line:6,condition:'x>1'}]});
 assert(!response(bp1).body.breakpoints[0].verified);
 nativeEvent({event:'breakpoints',lines:[7]});
 assert(messages.some(x=>x.event==='breakpoint'&&x.body.breakpoint.line===7&&x.body.breakpoint.verified));
 request('configurationDone');
 assert.deepEqual(commands.slice(-2),['breakpoints 7\n','stepIn\n']);
 nativeEvent({event:'breakpoints',lines:[7]});
 nativeEvent({event:'stopped',reason:'entry',line:1,depth:0,frames:[{name:'<main>',line:1}],variables:[]});
 assert(response(request('threads')).body.threads.length===1);
 assert(response(request('continue')).success);
 assert.equal(commands.at(-1),'continue\n');
 nativeEvent({event:'stopped',reason:'breakpoint',line:7,depth:0,frames:[{name:'<main>',line:7}],variables:[{name:'a',value:'41',type:'int'}]});
 assert.equal(response(request('stackTrace',{threadId:1})).body.stackFrames[0].line,7);
 const scope=response(request('scopes',{frameId:1})).body.scopes[0];
 assert.equal(response(request('variables',{variablesReference:scope.variablesReference})).body.variables[0].value,'41');
 request('stepIn');
 nativeEvent({event:'stopped',reason:'step',line:4,depth:1,frames:[{name:'add',line:4},{name:'<main>',line:7,variables:[{name:'a',value:'41',type:'int'}]}],variables:[{name:'x',value:'41',type:'int'},{name:'list',value:'lst (1 items)',children:[{name:'[0]',value:'42',type:'int'}]}]});
 assert.equal(response(request('stackTrace',{threadId:1})).body.stackFrames.length,2);
 const caller=response(request('scopes',{frameId:2})).body.scopes[0];
 assert.equal(response(request('variables',{variablesReference:caller.variablesReference})).body.variables[0].value,'41');
 const callee=response(request('scopes',{frameId:1})).body.scopes[0];
 const list=response(request('variables',{variablesReference:callee.variablesReference})).body.variables.find(v=>v.name==='list');
 assert.equal(response(request('variables',{variablesReference:list.variablesReference})).body.variables[0].value,'42');
 assert.deepEqual(response(request('variables',{variablesReference:scope.variablesReference})).body.variables,[]);
 assert(response(request('stepOut')).success);assert.equal(commands.at(-1),'stepOut\n');
 // Running termination immediately kills the backend.
 assert(response(request('disconnect')).success);assert.equal(kills,1);
 assert.equal(messages.filter(x=>x.event==='terminated').length,1);
 adapter.dispose();
 const denied=[];const untrusted=new LuminoDebugAdapter(m=>denied.push(m),{trusted:()=>false});
 untrusted.handleMessage({type:'request',seq:1,command:'launch',arguments:{program}});assert(!denied[0].success);untrusted.dispose();
}
function activationTests(){
 const Module=require('node:module'),original=Module._load,registered={};const disposable=()=>({dispose(){}});
 const mock={workspace:{isTrusted:true,getConfiguration:()=>({get:()=>''}),textDocuments:[]},
  window:{activeTextEditor:{document:{languageId:'lumino',uri:{scheme:'file',fsPath:program}}},showWarningMessage(){},showErrorMessage(){}},
  commands:{registerCommand:()=>disposable()},
  languages:{registerCompletionItemProvider(selector,p){registered.completion=p;return disposable();}},
  debug:{registerDebugConfigurationProvider(type,p){registered.config=p;return disposable();},
   registerDebugAdapterDescriptorFactory(type,p){registered.factory=p;return disposable();}},
  CompletionItem:class{constructor(label,kind){this.label=label;this.kind=kind;}},
  CompletionItemKind:{Keyword:1,TypeParameter:2,Function:3,Module:4},
  EventEmitter:class{constructor(){this.event=()=>disposable();}fire(){}dispose(){}},
  DebugAdapterInlineImplementation:class{constructor(adapter){this.adapter=adapter;}}
 };
 Module._load=function(name,...args){return name==='vscode'?mock:original.call(this,name,...args);};
 try{
  const {activate,simpleCandidates}=require('../vscode-extension/extension');
  activate({subscriptions:[]});
  assert(simpleCandidates('addm //Console// as //Console: c//','c.pr').some(x=>x.name==='println'));
  assert(simpleCandidates('','').some(x=>x.name==='int'));
  assert(simpleCandidates('','addm //').some(x=>x.name==='multitasks'));
  assert.equal(registered.config.resolveDebugConfiguration(undefined,{}).program,program);
  const inline=registered.factory.createDebugAdapterDescriptor({});assert(inline.adapter);
  inline.adapter.dispose();
 }finally{Module._load=original;}
}
async function nativeTests(exe){
 const child=cp.spawn(process.execPath,[path.resolve(__dirname,'../vscode-extension/debug-adapter.js')],{env:{...process.env,LUMINO_EXECUTABLE:exe,LUMINO_LEGACY:'0'},stdio:['pipe','pipe','pipe']});
 const messages=[],stderr=[];let seq=1,closed=false;
 child.stderr.on('data',b=>stderr.push(b.toString()));child.once('close',()=>closed=true);
 const parse=new FrameReader(m=>messages.push(m));child.stdout.on('data',b=>parse.push(b));
 function send(command,args={}){const id=seq++;child.stdin.write(frame({type:'request',seq:id,command,arguments:args}));return id;}
 async function wait(predicate){
  const limit=Date.now()+10000;
  while(Date.now()<limit){const found=messages.find(predicate);if(found)return found;if(closed)break;await new Promise(r=>setTimeout(r,10));}
  throw Error('DAP response timed out: '+JSON.stringify(messages)+'\n'+stderr.join(''));
 }
 async function request(command,args={}){const id=send(command,args);const r=await wait(m=>m.type==='response'&&m.request_seq===id);assert(r.success,r.message+'\n'+JSON.stringify(messages)+'\n'+stderr.join(''));return r.body;}
 function event(name,after=0){return wait(m=>m.type==='event'&&m.event===name&&m.seq>after);}
 try{
  await request('initialize');
  await request('launch',{program,stopOnEntry:false});await event('initialized');
  await request('setBreakpoints',{source:{path:program},breakpoints:[{line:7}]});
  await request('configurationDone');
  const stop=await event('stopped');assert.equal(stop.body.reason,'breakpoint');
  let stack=await request('stackTrace',{threadId:1});
  assert.equal(stack.stackFrames[0].line,7);
  let scopes=await request('scopes',{frameId:stack.stackFrames[0].id});
  let vars=await request('variables',{variablesReference:scopes.scopes[0].variablesReference});
  assert(vars.variables.some(v=>v.name==='a'&&v.value==='41'));
  await request('stepIn');
  const step=await event('stopped',stop.seq);
  stack=await request('stackTrace',{threadId:1});
  assert.equal(stack.stackFrames[0].line,4);
  await request('stepOut');
  const out=await event('stopped',step.seq);
  await request('continue');
  const exit=await event('exited',out.seq);assert.equal(exit.body.exitCode,0);
  await event('terminated');
  assert(messages.some(m=>m.event==='output'&&m.body.category==='stdout'&&m.body.output.includes('42')));
 }finally{child.stdin.end();child.kill();}
}
(async()=>{
 try{mockTests();activationTests();console.log('DAP framing, breakpoints, frames, variables, stepping, trust and process cleanup mock passed.');
 if(process.argv[2]){await nativeTests(path.resolve(process.argv[2]));console.log('Native debugger DAP integration passed.');}
 }finally{fs.rmSync(dir,{recursive:true,force:true});}
})().catch(e=>{console.error(e);process.exitCode=1;});
