'use strict';
const fs=require('node:fs');
const path=require('node:path');
const os=require('node:os');
const BUILTINS=['lumlan','Console','pkgExtension','multitasks','math','random','time','filemgr','OS','smanip','rescon'];
const NAME=/^[A-Za-z][A-Za-z0-9_]{0,63}$/;
const VERSION=/^(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})$/;
const RESERVED=new Set([...BUILTINS.map(n=>n.toLowerCase()),'con','prn','aux','nul',...Array.from({length:9},(_,i)=>'com'+(i+1)),...Array.from({length:9},(_,i)=>'lpt'+(i+1))]);
function packageHome(env=process.env,platform=process.platform){
 if(env.LUMINO_HOME)return path.resolve(env.LUMINO_HOME);
 if(platform==='win32'){if(!env.LOCALAPPDATA)throw Error('Set LOCALAPPDATA or LUMINO_HOME');return path.join(env.LOCALAPPDATA,'Lumino');}
 return env.XDG_DATA_HOME?path.join(env.XDG_DATA_HOME,'lumino'):path.join(env.HOME||os.homedir(),'.local','share','lumino');
}
function runtimePath(root,kind,override='',platform=process.platform,arch=process.arch){
 if(override)return override;
 if(platform==='win32'&&arch==='x64')return path.join(root,'runtime','windows-x64',kind+'.exe');
 return platform==='win32'?kind+'.exe':kind;
}
function validName(name){return typeof name==='string'&&NAME.test(name)&&!RESERVED.has(name.toLowerCase());}
function packageSpec(value){const [n,v,...rest]=value.split('@');return validName(n)&&(!v||VERSION.test(v))&&!rest.length&&!value.endsWith('@');}
function manifest(dir){const p=path.join(dir,'package.json');if(fs.statSync(p).size>65536)throw Error('Manifest exceeds 64 KiB');const m=JSON.parse(fs.readFileSync(p,'utf8'));if(!validName(m.name)||!VERSION.test(m.version)||!['lmpkg-1','lmpkg-2'].includes(m.format))throw Error('Invalid Lumino package.json (name, version, format)');return m;}
function moduleSource(name){return `function twice(x:(int); return:(int)):{\n    return x*2\n}\n`}
function nativeSource(name){return `#include "native_module.hpp"\n#include <string_view>\n\n#ifdef LUMINO_VERIFY_BUNDLED_ABI\nstatic_assert(std::string_view(__VERSION__)=="16.2.0" && BOOST_VERSION==109200 && __GLIBCXX__==20260807 && _GLIBCXX_USE_CXX11_ABI==1, "Use the exact GCC 16.2.0 / Boost 1.92.0 / libstdc++ ABI for the bundled Lumino engine");\n#endif\n\nLUMINO_EXPORT const char* lumino_native_abi(){return native_abi();}\nLUMINO_EXPORT const char* lumino_native_name(){return "${name}";}\nLUMINO_EXPORT NativeModule* lumino_native_open(const NativeHost*){\n    auto module = std::make_unique<NativeModule>();\n    module->functions["twice"] = native([](A args){\n        if(args.size()!=1)throw Error("twice expects one argument");\n        return integer(asint(args[0])*2);\n    });\n    return module.release();\n}\nLUMINO_EXPORT void lumino_native_close(NativeModule* module){delete module;}\n`}
function scaffold(parent,name,native,version='1.0.0',sdk){
 if(!validName(name)||!VERSION.test(version))throw Error('Invalid or reserved package name/version');
 const dest=path.join(parent,name);fs.mkdirSync(dest);
 try{
  const write=(file,value)=>fs.writeFileSync(path.join(dest,file),value,{flag:'wx'});
  write('package.json',JSON.stringify({format:native?'lmpkg-2':'lmpkg-1',name,version,...(native?{}:{lumino:'2.3-dev1'}),dependencies:{}},null,2)+'\n');
  write('test.lmno',`addm //Console, ${name}//\nConsole.init()\n${name}.init()\nassert(${name}.twice(21)==42)\nConsole.println(${name}.twice(21))\n`);
  if(native){
   fs.cpSync(sdk,path.join(dest,'sdk'),{recursive:true,errorOnExist:true,force:false});
   write(name+'.cpp',nativeSource(name));
   write('.gitignore','*.dll\n*.so\n*.lmpkg\nbuild/\n');
   write('README.md',`# ${name}\n\nNative Lumino 2.6.0-alpha2 module. Open this folder in VS Code. Use Lumino: Build Native Library, then Lumino: Build Package, then Lumino: Install Local Package. Open test.lmno and Run.\n\nWindows requires the matching MSYS2 UCRT64 GCC/Boost/libstdc++ toolchain used by the installed engine. The bundled Windows engine was built with GCC 16.2.0 and Boost 1.92.0. Set lumino.compilerPath if needed. Linux needs a matching GCC, Boost and libcurl development headers. SDK is experimental: C++ ABI is not stable. Build and install only trusted code. Increment the version before rebuilding an already distributed package. The DLL/SO is loaded from LUMINO_HOME/packages, not from this project directory.\n`);
  }else{write(name+'.lmno',moduleSource(name));write('.gitignore','*.lmpkg\n');write('README.md',`# ${name}\n\nOpen test.lmno and Run to test the source module. Use Lumino: Build Package to create a lmpkg-1 package. Use Lumino: Install Local Package to install it globally. Increment version before publishing.\n`);}
  return dest;
 }catch(e){fs.rmSync(dest,{recursive:true,force:true});throw e;}
}
function nativeBuildArgs(dir,m,platform=process.platform){if(m.format!=='lmpkg-2')throw Error('Select a native lmpkg-2 project');const win=platform==='win32';if(!win&&platform!=='linux')throw Error('Native SDK preview supports Windows and Linux only');return ['-std=c++23','-O2','-shared',...(!win?['-fPIC','-pthread']:[]),'-I',path.join(dir,'sdk'),path.join(dir,m.name+'.cpp'),'-o',path.join(dir,m.name+(win?'.dll':'.so')),...(win?['-lws2_32','-lmswsock','-lwinhttp','-lshell32']:[])];}
function readSmall(file){try{const st=fs.lstatSync(file);if(!st.isFile()||st.size>262144)return '';return fs.readFileSync(file,'utf8');}catch{return '';}}
function exported(source){return [...new Set([...source.matchAll(/\bdefin\s*\(\s*(?:name\s*:\s*\(string\)\s*=\s*)?"([A-Za-z]\w*)"/g),...source.matchAll(/\b(?:var|dynamique|function)\s+([A-Za-z]\w*)/g)].map(m=>m[1]))];}
function discover(dir,home){const found=Object.create(null);for(const d of [dir,path.join(dir,'modules'),path.join(home,'packages')]){let entries;try{entries=fs.readdirSync(d,{withFileTypes:true}).slice(0,1000);}catch{continue;}for(const e of entries){let n,p;if(e.isFile()&&e.name.endsWith('.lmno')){n=e.name.slice(0,-5);p=path.join(d,e.name);}else if(d===path.join(home,'packages')&&e.isDirectory()&&NAME.test(e.name)){n=e.name;p=path.join(d,n,n+'.lmno');if(!fs.existsSync(path.join(d,n,'package.lmpkg')))continue;}else continue;if(!NAME.test(n)||BUILTINS.includes(n)||found[n])continue;found[n]={file:fs.existsSync(p)?p:null,members:exported(readSmall(p))};}}return found;}
function syntaxError(stderr,lineCount){const m=stderr.match(/\bline\s+(\d+):\s*([^\r\n]*)/i);return {line:m?Math.max(0,Math.min(lineCount-1,Number(m[1])-1)):0,message:m?m[2].replace(/\s+\[byte-column \d+, byte-length \d+\]$/,''):stderr.trim().replace(/^LuminoError:\s*/,'')||'Syntax check failed'};}
module.exports={packageHome,runtimePath,validName,packageSpec,manifest,scaffold,nativeBuildArgs,discover,syntaxError,exported};
