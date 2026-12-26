'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs'),os=require('node:os'),path=require('node:path');
const cp=require('node:child_process');
const root=path.resolve(__dirname,'..'),engine=path.resolve(process.argv[2]);
const lpm=path.resolve(process.argv[3]);
const ext=path.join(root,'vscode-extension'),lang=require(path.join(ext,'language')),dev=require(path.join(ext,'devtools'));
const snippets=require(path.join(ext,'snippets/lumino.json'));
const env={...process.env,LUMINO_LEGACY:'0'};
const tmp=fs.mkdtempSync(path.join(os.tmpdir(),'alpha2-tools-'));
env.LUMINO_HOME=path.join(tmp,'home');
function run(exe,args,cwd=tmp) {
 const r=cp.spawnSync(exe,args,{cwd,env,encoding:'utf8',timeout:30000});
 assert.equal(r.status,0,`${exe} ${args}: ${r.error||r.stderr||r.stdout}`);
 return r.stdout;
}
function script(name,source,expected){
 const f=path.join(tmp,name+'.lmno');fs.writeFileSync(f,source);
 assert.match(run(engine,[f]),expected);
}
try {
 const source='addm //Console, multitasks// as //Console: c, multitasks: mt//\nfunction twice(x:(int); return:(int)):{return x*2}\ndynamique value=42';
 assert(lang.candidates(source,'c.').some(x=>x.name==='println'));
 assert(lang.candidates(source,'mt.').some(x=>x.name==='thread'));
 assert(lang.candidates(source,'').some(x=>x.name==='twice'));
 assert(lang.candidates(source,'').some(x=>x.name==='value'));
 assert(lang.candidates(source,'addm //').some(x=>x.name==='pkgExtension'));
 assert(!lang.candidates(source,'addm //').some(x=>x.name==='lumlan'));
 assert(lang.hover(source,'println','c.').includes('newline'));
 assert.deepEqual(dev.exported('function twice(x:(int); return:(int)):{return x*2}'),['twice']);
 for(const name of ['Console','pkgExtension','multitasks'])assert(!dev.validName(name));
 const expand=x=>(Array.isArray(x)?x.join('\n'):x).replace(/\$\{\d+:([^}]+)\}/g,'$1').replace(/\$\d+/g,'');
 script('main',expand(snippets.Main.body),/Hello World!/);
 script('function','addm //Console//\nConsole.init()\n'+expand(snippets.Function.body)+'\nConsole.println(name(21))',/21/);
 const project=dev.scaffold(tmp,'newAlpha',false);
 assert.match(run(engine,[path.join(project,'test.lmno')],project),/42/);
 const internal=run(lpm,['list','--int']);
 for(const mod of ['Console','multitasks','pkgExtension'])assert(internal.includes(mod));
 assert(!internal.includes('lumlan'));
 run(lpm,['init','helloAlpha']);
 const pkg=path.join(tmp,'helloAlpha');
 run(lpm,['build'],pkg);
 run(lpm,['install',path.join(pkg,'helloAlpha-0.1.0.lmpkg')]);
 run(lpm,['verify','helloAlpha']);
 script('package','addm //helloAlpha//\nhelloAlpha.init()\nhelloAlpha.hello()',/Hello!/);
 console.log('ALPHA2_TOOLS_OK: strict-syntax snippets, completions, module scaffolding and LPM init/build/install/run');
}finally{fs.rmSync(tmp,{recursive:true,force:true});}
