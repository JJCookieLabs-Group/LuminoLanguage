'use strict';
const fs=require('node:fs'),path=require('node:path'),cp=require('node:child_process');
const {StringDecoder}=require('node:string_decoder');

function runtimePath(configured='',platform=process.platform){
 return configured|| (platform==='win32'?'lumino.exe':'lumino');
}
function samePath(a,b){if(typeof a!=='string'||typeof b!=='string')return false;
 const x=path.resolve(a),y=path.resolve(b);
 return process.platform==='win32'?x.toLowerCase()===y.toLowerCase():x===y;
}
const MAX_MESSAGE=4*1024*1024;
function frame(message){
 const body=Buffer.from(JSON.stringify(message),'utf8');
 return Buffer.concat([Buffer.from('Content-Length: '+body.length+'\r\n\r\n','ascii'),body]);
}
class FrameReader {
 constructor(onMessage){this.buffer=Buffer.alloc(0);this.length=null;this.onMessage=onMessage;}
 push(chunk){
  this.buffer=Buffer.concat([this.buffer,Buffer.from(chunk)]);
  while(true){
   if(this.length===null){
    const end=this.buffer.indexOf('\r\n\r\n');
    if(end<0){if(this.buffer.length>8192)throw Error('DAP header too long');return;}
    if(end>8192)throw Error('DAP header too long');
    const header=this.buffer.subarray(0,end).toString('ascii');
    const lengths=[...header.matchAll(/^Content-Length:\s*(\d+)\s*$/gim)];
    if(lengths.length!==1)throw Error('Missing or duplicate DAP Content-Length');
    this.length=Number(lengths[0][1]);
    if(!Number.isSafeInteger(this.length)||this.length<1||this.length>MAX_MESSAGE)throw Error('DAP message length invalid');
    this.buffer=this.buffer.subarray(end+4);
   }
   if(this.buffer.length<this.length)return;
   const body=this.buffer.subarray(0,this.length);this.buffer=this.buffer.subarray(this.length);this.length=null;
   this.onMessage(JSON.parse(body.toString('utf8')));
  }
 }
}
class LuminoDebugAdapter {
 constructor(send,{spawn=cp.spawn,executable='',trusted=()=>true}={}){
  this.send=send;this.spawn=spawn;this.executable=executable;this.trusted=trusted;
  this.seq=1;this.proc=null;this.program=null;this.launchRequest=null;this.ready=false;
  this.configured=false;this.running=false;this.stopped=null;this.ended=false;this.disposed=false;
  this.breakpoints=[];this.breakpointBatches=[];this.nextBreakId=1;this.frames=[];this.variables=[];this.ref=1;this.variableRefs=new Map();this.frameRefs=new Map();
  this.stderrBuffer='';this.stderrDecoder=new StringDecoder('utf8');this.stdoutDecoder=new StringDecoder('utf8');
 }
 emit(message){if(!this.disposed)this.send({seq:this.seq++,...message});}
 response(req,body={},success=true,message){this.emit({type:'response',request_seq:req.seq,command:req.command,success,...(success?{body}:{message:message||'Request failed'})});}
 event(event,body={}){this.emit({type:'event',event,body});}
 output(category,output){if(output)this.event('output',{category,output});}
 command(line){
  if(!this.proc||!this.proc.stdin?.writable||this.ended)return false;
  this.proc.stdin.write(line+'\n');return true;
 }
 finish(code=1){
  if(this.ended)return;
  this.ended=true;this.running=false;this.stopped=null;
  clearTimeout(this.startTimer);clearTimeout(this.killTimer);
  if(this.launchRequest){this.response(this.launchRequest,{},false,'Lumino debugger exited before handshake. Verify installed runtime supports --debug.');this.launchRequest=null;}
  this.event('exited',{exitCode:Number.isInteger(code)?code:1});
  this.event('terminated');
 }
 launch(req,args){
  if(!this.trusted())throw Error('Trust this workspace before running Lumino.');
  if(this.proc||this.ended)throw Error('A debug session can launch only one program.');
  if(typeof args.program!=='string'||path.extname(args.program).toLowerCase()!=='.lmno')throw Error('Provide a .lmno program.');
  const program=path.resolve(args.program),cwd=args.cwd?path.resolve(args.cwd):path.dirname(program);
  if(!fs.statSync(program).isFile())throw Error('Lumino source file not found.');
  if(!fs.statSync(cwd).isDirectory())throw Error('Working directory not found.');
  if(args.args?.length)throw Error('Program arguments are not supported by this debugger.');
  this.program=program;this.stopOnEntry=!!args.stopOnEntry;this.noDebug=!!args.noDebug;this.launchRequest=req;
  this.proc=this.spawn(runtimePath(this.executable),this.noDebug?[program]:['--debug',program],{cwd,windowsHide:true,shell:false,stdio:[this.noDebug?'ignore':'pipe','pipe','pipe']});
  this.proc.stdout.on('data',chunk=>this.output('stdout',this.stdoutDecoder.write(chunk)));
  this.proc.stderr.on('data',chunk=>this.stderr(this.stderrDecoder.write(chunk)));
  this.proc.stdin?.on('error',()=>{});
  this.proc.on('error',e=>{this.output('stderr','Lumino launch failed: '+e.message+'\n');if(this.launchRequest){this.response(this.launchRequest,{},false,'Could not start installed Lumino: '+e.message);this.launchRequest=null;}this.finish(1);});
  this.proc.on('close',(code)=>{this.output('stdout',this.stdoutDecoder.end());this.stderr(this.stderrDecoder.end());if(this.stderrBuffer)this.output('stderr',this.stderrBuffer);this.stderrBuffer='';this.finish(code);});
  if(this.noDebug){
   this.ready=true;this.response(req);this.launchRequest=null;this.event('initialized');this.running=true;
  }else this.startTimer=setTimeout(()=>{if(!this.ready&&!this.ended){this.output('stderr','Lumino debugger handshake timed out. Install a runtime with --debug support.\n');this.proc.kill();this.finish(1);}},10000);
 }
 stderr(chunk){
  if(this.noDebug){this.output('stderr',chunk);return;}
  this.stderrBuffer+=chunk;
  let end;while((end=this.stderrBuffer.indexOf('\n'))!==-1){
   const line=this.stderrBuffer.slice(0,end).replace(/\r$/,'');this.stderrBuffer=this.stderrBuffer.slice(end+1);
   if(line.length>MAX_MESSAGE){this.output('stderr','[oversized debug event discarded]\n');continue;}
   if(line.startsWith('LUMINO_DEBUG ')){
    try{this.backend(JSON.parse(line.slice(13)));}catch(e){this.output('stderr','Invalid native debug event: '+e.message+'\n');}
   }else this.output('stderr',line+'\n');
  }
  if(this.stderrBuffer.length>MAX_MESSAGE){this.output('stderr',this.stderrBuffer.slice(0,MAX_MESSAGE)+'\n[debug output truncated]\n');this.stderrBuffer='';}
 }
 backend(message){
  if(!message||typeof message.event!=='string')throw Error('Missing event name');
  if(this.ended)return;
  if(message.event==='ready'){
   if(this.ready||message.version!==1)throw Error('Unsupported or duplicate debugger handshake');
   this.ready=true;clearTimeout(this.startTimer);
   if(this.launchRequest){this.response(this.launchRequest);this.launchRequest=null;}
   this.event('initialized');this.startIfConfigured();
  }else if(message.event==='breakpoints'){
   const lines=new Set(Array.isArray(message.lines)?message.lines:[]);
   const batch=this.breakpointBatches.shift()||[];
   for(const bp of this.breakpoints){
    if(!batch.includes(bp.id))continue;
    if(bp.unsupported)continue;
    bp.verified=lines.has(bp.line);
    this.event('breakpoint',{reason:'changed',breakpoint:this.dapBreakpoint(bp)});
   }
  }else if(message.event==='stopped'){
   if(!this.ready||!Number.isSafeInteger(message.line)||message.line<1)throw Error('Invalid stopped event');
   this.running=false;this.stopped=message;this.variableRefs.clear();this.frameRefs.clear();
   const rawFrames=Array.isArray(message.frames)?message.frames:[];
   this.frames=rawFrames.length?rawFrames.map((f,i)=>({id:i+1,name:String(f.name||'<main>'),line:Number.isSafeInteger(f.line)&&f.line>0?f.line:message.line,column:1,source:{name:path.basename(this.program),path:this.program}})):
    [{id:1,name:'<main>',line:message.line,column:1,source:{name:path.basename(this.program),path:this.program}}];
   const register=items=>{
    const ref=++this.ref;
    const variables=(Array.isArray(items)?items:[]).map(v=>{
     const children=Array.isArray(v.children)&&v.children.length?register(v.children):0;
     return {name:String(v.name),value:String(v.value),...(v.type!==undefined?{type:String(v.type)}:{}),variablesReference:children};
    });
    this.variableRefs.set(ref,variables);return ref;
   };
   this.frameRefs.set(1,register(message.variables));
   rawFrames.slice(1).forEach((f,i)=>{if(Array.isArray(f.variables))this.frameRefs.set(i+2,register(f.variables));});
   const reason=['breakpoint','step','entry'].includes(message.reason)?message.reason:'pause';
   this.event('stopped',{reason,threadId:1,allThreadsStopped:true});
  }else if(message.event==='exited'){
   // The child close event follows its stdout/stderr flush; let it publish
   // the final DAP exit and termination messages.
   this.nativeExit=message.code;
  }
 }
 dapBreakpoint(bp){
  return {id:bp.id,line:bp.line,verified:!!bp.verified,source:{name:path.basename(this.program),path:this.program},
    ...(!bp.verified?{message:bp.unsupported||'Not confirmed by the runtime (only executable main-file lines can stop).'}:{})};
 }
 setBreakpoints(req,args){
  const given=args.breakpoints||((args.lines||[]).map(line=>({line})));
  if(!Array.isArray(given))throw Error('Invalid breakpoint list');
  if(!samePath(args.source?.path,this.program)||this.noDebug){
   this.response(req,{breakpoints:given.map(bp=>({verified:false,line:bp.line,message:'Only the launched main source is debugged.'}))});return;
  }
  this.breakpoints=given.map(bp=>({
   id:this.nextBreakId++,line:bp.line,verified:false,
   unsupported:!Number.isSafeInteger(bp.line)||bp.line<1?'Invalid source line.':
    bp.condition||bp.hitCondition||bp.logMessage?'Conditional, hit-count and log breakpoints are not supported.':null
  }));
  this.response(req,{breakpoints:this.breakpoints.map(bp=>this.dapBreakpoint(bp))});
  if(this.ready)this.sendBreakpoints();
 }
 sendBreakpoints(){
  const lines=[...new Set(this.breakpoints.filter(b=>!b.unsupported).map(b=>b.line))];
  if(this.command('breakpoints'+(lines.length?' '+lines.join(' '):'')))this.breakpointBatches.push(this.breakpoints.map(b=>b.id));
 }
 startIfConfigured(){
  if(!this.configured||!this.ready||this.running||this.stopped||this.noDebug||this.ended)return;
  this.sendBreakpoints();this.running=true;this.command(this.stopOnEntry?'stepIn':'continue');
 }
 resume(req,command){
  if(!this.stopped||this.ended)throw Error('Program is not stopped.');
  if(!this.command(command))throw Error('Debugger process is unavailable.');
  this.stopped=null;this.frames=[];this.variables=[];this.variableRefs.clear();this.frameRefs.clear();this.running=true;
  this.response(req,command==='continue'?{allThreadsContinued:true}:{});
  this.event('continued',{threadId:1,allThreadsContinued:true});
 }
 terminate(req){
  this.response(req);
  if(this.ended||!this.proc){this.finish(0);return;}
  if(!this.noDebug&&this.stopped)this.command('terminate');else this.proc.kill();
  clearTimeout(this.killTimer);this.killTimer=setTimeout(()=>{if(!this.ended)this.proc.kill();},500);
 }
 handleMessage(req){
  if(!req||req.type!=='request'||!Number.isSafeInteger(req.seq)||typeof req.command!=='string')return;
  const args=req.arguments||{};
  try{switch(req.command){
   case 'initialize':this.response(req,{supportsConfigurationDoneRequest:true,supportsTerminateRequest:true});break;
   case 'launch':this.launch(req,args);break;
   case 'setBreakpoints':this.setBreakpoints(req,args);break;
   case 'setExceptionBreakpoints':this.response(req,{breakpoints:[]});break;
   case 'configurationDone':this.configured=true;this.response(req);this.startIfConfigured();break;
   case 'threads':this.response(req,{threads:this.ended?[]:[{id:1,name:'Lumino main'}]});break;
   case 'stackTrace':{
    const frames=this.stopped?this.frames:[];
    const start=Math.max(0,Number(args.startFrame)||0),levels=Math.max(0,Number(args.levels)||0);
    this.response(req,{stackFrames:levels?frames.slice(start,start+levels):frames.slice(start),totalFrames:frames.length});break;
   }
   case 'scopes':this.response(req,{scopes:this.stopped&&this.frameRefs.has(args.frameId)?[{name:'Visible variables',variablesReference:this.frameRefs.get(args.frameId),expensive:false}]:[]});break;
   case 'variables':{const vars=this.stopped?this.variableRefs.get(args.variablesReference)||[]:[];const start=Math.max(0,Number(args.start)||0),count=Math.max(0,Number(args.count)||0);this.response(req,{variables:count?vars.slice(start,start+count):vars.slice(start)});break;}
   case 'continue':case 'next':case 'stepIn':case 'stepOut':this.resume(req,req.command);break;
   case 'disconnect':case 'terminate':this.terminate(req);break;
   default:this.response(req,{},false,'Unsupported Lumino debug request: '+req.command);
  }}catch(e){if(req===this.launchRequest)this.launchRequest=null;this.response(req,{},false,e.message);}
 }
 dispose(){
  this.disposed=true;clearTimeout(this.startTimer);clearTimeout(this.killTimer);
  if(this.proc&&!this.ended){this.command('terminate');this.proc.kill();}
 }
}
if(require.main===module){
 const adapter=new LuminoDebugAdapter(m=>process.stdout.write(frame(m)),{executable:process.env.LUMINO_EXECUTABLE||''});
 const reader=new FrameReader(m=>adapter.handleMessage(m));
 process.stdin.on('data',chunk=>{try{reader.push(chunk);}catch(e){process.stderr.write(e.message+'\n');adapter.dispose();process.exitCode=1;process.stdin.destroy();}});
 process.stdin.on('end',()=>adapter.dispose());
 process.on('SIGTERM',()=>{adapter.dispose();process.exit(0);});
}
module.exports={LuminoDebugAdapter,FrameReader,frame,runtimePath};
