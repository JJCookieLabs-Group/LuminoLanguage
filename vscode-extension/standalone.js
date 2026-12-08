'use strict';
const path = require('node:path');
// VS Code tasks require a workspace. A terminal also works in a file-only window.
// Pass paths as arguments, not as shell source; Windows uses an encoded script
// with single-quoted PowerShell literals to avoid shell expansion/injection.
function terminalOptions(name, exe, args, cwd, platform=process.platform, env=process.env) {
  if (platform === 'win32') {
    const quote = value => "'"+String(value).replace(/'/g,"''")+"'";
    const invoke = ['&',quote(exe),...args.map(quote)].join(' ');
    const script = `$ErrorActionPreference='Stop'; $code=1; try { ${invoke}; $code=$LASTEXITCODE } catch { Write-Host $_ -ForegroundColor Red }; Write-Host ("\n[Lumino] Exit code: "+$code); [void](Read-Host 'Press Enter to close'); exit $code`;
    return {name,cwd,shellPath:path.win32.join(env.SystemRoot||'C:\\Windows','System32','WindowsPowerShell','v1.0','powershell.exe'),shellArgs:['-NoLogo','-NoProfile','-EncodedCommand',Buffer.from(script,'utf16le').toString('base64')]};
  }
  return {name,cwd,shellPath:'/bin/sh',shellArgs:['-c','"$@"; code=$?; printf "\\n[Lumino] Exit code: %s\\nPress Enter to close: " "$code"; IFS= read -r reply; exit "$code"','lumino',exe,...args]};
}
module.exports={terminalOptions};
