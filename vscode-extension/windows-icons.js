'use strict';
const fs = require('node:fs/promises');
const path = require('node:path');
const { execFile } = require('node:child_process');
const { promisify } = require('node:util');
const exec = promisify(execFile);

// Never edit the protected UserChoice key, a shared app ProgID, HKLM or PATH.
// Register only this user's Lumino file icons when the user requests it.
function ownedProgId(id, ext) {
  return typeof id === 'string' && (
    id.toLowerCase() === 'lumino.' + ext ||
    id.toLowerCase() === 'vscode.' + ext ||
    id.toLowerCase() === 'vscodeinsiders.' + ext
  );
}
async function installIcons(extensionRoot, appPath, options = {}) {
  const run = options.run || ((exe, args) => exec(exe, args, { windowsHide: true }));
  const files = options.files || fs;
  const local = options.local || process.env.LOCALAPPDATA;
  if (!local) throw Error('LOCALAPPDATA is not available.');
  const dir = path.join(local, 'Lumino', 'FileIcons');
  const base = 'HKCU\\Software\\Classes\\';
  const userChoice = 'HKCU\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\';
  async function get(key, value) {
    try {
      const {stdout} = await run('reg.exe', ['query', key, ...(value ? ['/v',value] : ['/ve'])]);
      return stdout.match(/\sREG_(?:EXPAND_)?SZ\s+([^\r\n]+)/)?.[1].trim() || '';
    } catch (e) {
      // REG QUERY returns exit code 1 for a missing key/value.
      if (e.code === 1) return '';
      throw e;
    }
  }
  async function set(key, value) {
    await run('reg.exe', ['add',key,'/ve','/t','REG_SZ','/d',value,'/f']);
  }
  const done=[], limited=[];
  await files.mkdir(dir,{recursive:true});
  for (const ext of ['lmno','lasm']) {
    const suffix='.'+ext;
    const target=path.join(dir,'file-'+ext+'.ico');
    await files.copyFile(path.join(extensionRoot,'images','file-'+ext+'.ico'),target);
    const icon='"'+target+'",0';
    const chosen=await get(userChoice+suffix+'\\UserChoice','ProgId');
    const existing=await get('HKCR\\'+suffix);
    const id=chosen||existing;
    await set(base+suffix+'\\DefaultIcon',icon);
    if(!id) {
      // Only a previously unassociated extension gets a new default handler.
      const own='Lumino.'+ext;
      await set(base+own, ext==='lasm'?'Lumino Assembly':'Lumino Source');
      await set(base+own+'\\DefaultIcon',icon);
      await set(base+own+'\\shell\\open\\command','"'+appPath+'" "%1"');
      await set(base+suffix,own);
      done.push(suffix);
    } else if(ownedProgId(id,ext)) {
      await set(base+id+'\\DefaultIcon',icon);
      done.push(suffix);
    } else {
      limited.push(suffix);
    }
  }
  try { await run('ie4uinit.exe',['-show']); } catch {}
  return {done,limited};
}
module.exports={installIcons,ownedProgId};
