'use strict';
const assert=require('node:assert/strict');
const S=require('../vscode-extension/standalone');
const {spawnSync}=require('node:child_process');
const args=['a b',"a'b",'$(echo unsafe)','x; echo unsafe'];
const opt=S.terminalOptions('test',process.execPath,['-e','console.log(JSON.stringify(process.argv.slice(1)))',...args],process.cwd(),'linux');
assert.deepEqual(opt.shellArgs.slice(-4),args);
if(process.platform!=='win32'){
  const r=spawnSync(opt.shellPath,opt.shellArgs,{input:'\n',encoding:'utf8',cwd:opt.cwd});
  assert.equal(r.status,0);assert.deepEqual(JSON.parse(r.stdout.split('\n')[0]),args);
}
const win=S.terminalOptions('test',"C:\\Users\\O'Neil\\lumino.exe",["C:\\a b\\$file's.lmno"],'C:\\a b','win32',{});
const script=Buffer.from(win.shellArgs[3],'base64').toString('utf16le');
assert.ok(script.includes("& 'C:\\Users\\O''Neil\\lumino.exe' 'C:\\a b\\$file''s.lmno'"));
if(process.platform==='win32'){
 const launch=S.terminalOptions('test',process.execPath,['-e','console.log(JSON.stringify(process.argv.slice(1)))',...args],process.cwd());
 const r=spawnSync(launch.shellPath,launch.shellArgs,{input:'\n',encoding:'utf8',cwd:launch.cwd,timeout:15000});
 assert.equal(r.status,0,r.stderr);assert.ok(r.stdout.includes(JSON.stringify(args)),r.stdout);
}
console.log('Standalone launch tests passed');
