'use strict';
const {modules,docs,apiMethods,stringMethods}=require('./members.json');
const keywords='addm as from use var dynamique if else while for in break continue pass return try except finally default switch case raise assert exit enum lambda extends class self super load AND OR NOT BAND BOR XOR BNOT LSHIFT RSHIFT TRUE FALSE VOID NULL int float string str bool lst dct void any tmp global const byte bytes char tuple set complex function'.split(' ');
function aliases(source){const map=Object.create(null);for(const m of source.matchAll(/\baddm\s+\/\/\s*([A-Za-z_][\w,\s]*)\/\/(?:\s+as\s+\/\/([A-Za-z_][\w,:\s]*)\/\/)?/g)){const names=m[1].split(',').map(n=>n.trim()),pairs=Object.create(null);if(m[2]){if(names.length===1&&/^\s*[A-Za-z_]\w*\s*$/.test(m[2]))pairs[names[0]]=m[2].trim();else for(const entry of m[2].split(',')){const [name,alias]=entry.split(':').map(n=>n.trim());if(names.includes(name)&&alias)pairs[name]=alias;}}for(const name of names)if(/^[A-Za-z_]\w*$/.test(name))map[pairs[name]||name]=name;}return map;}
const fixedTypes='int8 uint8 int16 uint16 int32 uint32 int64 uint64 float32 float64 ptr'.split(' ');
function defaultImports(source){
 const code=source.replace(/\^[\s\S]*?\^|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'/g,match=>match.replace(/[^\n]/g,' '));
 return [...new Set([...code.matchAll(/\baddm\s+\/\/\s*([A-Za-z_][\w,\s]*)\/\/\s+as\s+#default#/g)].flatMap(m=>m[1].split(',').map(n=>n.trim()).filter(n=>/^[A-Za-z_]\w*$/.test(n))))];
}
function dotImports(source){
 const code=source.replace(/\^[\s\S]*?\^|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'/g,match=>match.replace(/[^\n]/g,' '));
 return [...new Set([...code.matchAll(/\baddm\s+\/\/\s*([A-Za-z_][\w,\s]*)\/\/\s+as\s+\.(?!\w)/g)].flatMap(m=>m[1].split(',').map(n=>n.trim()).filter(n=>/^[A-Za-z_]\w*$/.test(n))))];
}
function dotMembers(source){return uniqueMembers(dotImports(source));}
function defaultMembers(source){return uniqueMembers(defaultImports(source));}
function uniqueMembers(imports){
 const found=new Map(),conflicts=new Set();
 for(const mod of imports)for(const name of modules[mod]||[]){
  if(name==='init'||name.startsWith('_'))continue;
  if(found.has(name))conflicts.add(name);else found.set(name,mod);
 }
 return [...found].filter(([name])=>!conflicts.has(name));
}
function defaultImportPrefix(prefix){
 return /\baddm\s+\/\/\s*[A-Za-z_]\w*(?:\s*,\s*[A-Za-z_]\w*)*\s*\/\/\s+as\s+(?:#\w*|\.)?$/.test(prefix);
}
const conversions={dict:'Parse a data object into dct',dct:'Alias of dict()',list:'Parse a sequence into lst',lst:'Alias of list()',tuple:'Convert parsed collection to tuple',set:'Convert parsed collection to unique values',bytes:'Convert collection of integers 0–255 into bytes',int:'Parse a decimal integer',float:'Parse a finite number',bool:'Parse TRUE/FALSE, true/false, 0/1',byte:'Parse an integer 0–255',char:'Require exactly one character',complex:'Parse a number or pair (real, imaginary)',value:'Parse any supported literal without executing code',str:'Return the string unchanged',string:'Return the string unchanged'};
function conversionItems(){return [{name:'smanip',kind:'member',doc:'Integrated string manipulation namespace (initialize smanip first)'},...Object.entries(conversions).map(([name,doc])=>({name,kind:'member',doc:name+'() — '+doc+' (legacy direct string conversion)'}))];}
function isString(source,name){return [...source.matchAll(/\bvar\s+([A-Za-z_]\w*)\s*:\s*\((?:const\s+|tmp\s+|global\s+)*(?:string|str)\)/g)].some(m=>m[1]===name)||[...source.matchAll(/\bvar\s+([A-Za-z_]\w*)\s*=\s*["']/g)].some(m=>m[1]===name);}
function candidates(source,prefix,local={}){
 const map=aliases(source),names=[...new Set([...Object.keys(modules).filter(x=>!x.includes('.')&&x!=='lumlan'),...Object.keys(local)])];
 if(defaultImportPrefix(prefix))return [{name:'.',kind:'keyword',doc:'Import into the explicit dot namespace.'},{name:'#default#',kind:'keyword',doc:'Import public module symbols without removing the namespace.'}];
 const entry=(name,mod)=>({name,kind:'member',doc:docs[`${mod}.${name}`]||`${mod}.${name} — Lumino 2.6.0`});
 if(/#\[\s*(?:[A-Za-z_]\w*\s*,\s*)*\w*$/.test(prefix))return Object.keys(map).map(name=>({name,kind:'module'}));
 if(/\baddm\s+\/\/\s*(?:[A-Za-z_]\w*\s*,\s*)*\w*$/.test(prefix)||/\bfrom\s+#\w*$/.test(prefix))return names.map(name=>({name,kind:'module'}));
 if(/\.smanip\.\w*$/.test(prefix))return stringMethods.map(n=>entry(n,'smanip'));
 if(/\b[A-Za-z_]\w*\.api\.\w*$/.test(prefix))return apiMethods.map(name=>({name,kind:'member',doc:docs[`api.${name}`]}));
 const p=prefix.match(/\b([A-Za-z_]\w*)\.path\.\w*$/);if(p&&(map[p[1]]||p[1])==='OS')return modules['OS.path'].map(n=>entry(n,'OS.path'));
 if(/['"]\.\w*$/.test(prefix))return conversionItems();
 if(/(?:^|[\s(=,+*\-/:;{])\.\w*$/.test(prefix)&&dotImports(source).length)return [{name:'init',kind:'member',doc:'Initialize the default modules.'},...dotMembers(source).map(([name,mod])=>entry(name,mod))];
 const m=prefix.match(/\b([A-Za-z_]\w*)\.\w*$/)||prefix.match(/from\s+#([A-Za-z_]\w*)#\s+use\s*\{\s*(?:function\(\s*"?)?\w*$/);
 if(m){const mod=map[m[1]]||m[1];if(isString(source,m[1])&&!map[m[1]])return conversionItems();return [...new Set([...(modules[mod]||[]),...(local[mod]?.members||[]),...(names.includes(mod)?['init']:[])])].map(n=>entry(n,mod));}
 const symbols=[...source.matchAll(/\b(?:var|dynamique)\s+([A-Za-z_]\w*)/g)].map(m=>m[1]);const funcs=[...source.matchAll(/\bfunction\s+([A-Za-z_]\w*)\s*\(/g),...source.matchAll(/\bdefin\s*\(\s*(?:name\s*:\s*\(string\)\s*=\s*)?"([A-Za-z_]\w*)"/g)].map(m=>m[1]);
 return [...new Set(keywords)].map(name=>({name,kind:'keyword'})).concat(Object.keys(map).map(name=>({name,kind:'module'})),[...new Set(symbols)].map(name=>({name,kind:'variable'})),[...new Set(funcs)].map(name=>({name,kind:'member'})),defaultMembers(source).filter(([name])=>!keywords.includes(name)&&!symbols.includes(name)&&!funcs.includes(name)&&!Object.hasOwn(map,name)).map(([name,mod])=>entry(name,mod)));
}
function hover(source,word,prefix){if(/\.smanip\.$/.test(prefix))return docs[`smanip.${word}`];if(conversions[word]&&/['"]\.$/.test(prefix))return word+'() — '+conversions[word];if(/\b[A-Za-z_]\w*\.api\.$/.test(prefix))return docs[`api.${word}`];const a=aliases(source),p=prefix.match(/\b([A-Za-z_]\w*)\.path\.$/);if(p&&(a[p[1]]||p[1])==='OS')return docs[`OS.path.${word}`];const m=prefix.match(/\b([A-Za-z_]\w*)\.$/);if(!m)return;const mod=a[m[1]]||m[1];if(isString(source,m[1])&&conversions[word]&&!a[m[1]])return word+'() — '+conversions[word];return docs[`${mod}.${word}`]||((modules[mod]||[]).includes(word)?`${mod}.${word} — Lumino 2.6.0`:undefined);}
module.exports={aliases,candidates,hover,fixedTypes,defaultImports,defaultMembers,defaultImportPrefix,dotImports,dotMembers};
