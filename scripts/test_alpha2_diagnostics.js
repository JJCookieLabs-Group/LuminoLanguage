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

// Editor-side automatic checks were retired in the thin extension. The parser
// and diagnostic-range mapping tests above remain independent of VS Code.
console.log("ALPHA2_NATIVE_DIAGNOSTICS_OK");
