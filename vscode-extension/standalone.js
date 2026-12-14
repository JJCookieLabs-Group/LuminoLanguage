'use strict';
const path=require('node:path');
// VS Code tasks require a workspace. A real terminal is used for files outside
// a workspace, preserving interactive console input and the source directory.
function options(name,exe,args,cwd,platform=process.platform,env=process.env){
 const result={name:'Lumino: '+name,cwd,isTransient:true};
 if(platform==='win32'){
  // Encode data separately from the PowerShell program. Paths, whitespace,
  // apostrophes, Unicode and shell metacharacters never become script syntax.
  const data=Buffer.from(JSON.stringify({exe,args}),'utf8').toString('base64');
  const script=[
   "$ErrorActionPreference = 'Stop'",
   "$exitCode = 1",
   "$spec = ConvertFrom-Json ([Text.Encoding]::UTF8.GetString([Convert]::FromBase64String('"+data+"')))",
   "try { $exe = [string]$spec.exe; [string[]]$argv = @($spec.args); & $exe @argv; $exitCode = $LASTEXITCODE; if ($null -eq $exitCode) { $exitCode = 0 } } catch { Write-Host $_.Exception.Message -ForegroundColor Red }",
   "Write-Host ('[Lumino] Exit code: ' + $exitCode)",
   "[void](Read-Host 'Press Enter to close this terminal')",
   "exit $exitCode"
  ].join('\n');
  result.shellPath=path.win32.join(env.SystemRoot||'C:\\Windows','System32','WindowsPowerShell','v1.0','powershell.exe');
  result.shellArgs=['-NoLogo','-NoProfile','-EncodedCommand',Buffer.from(script,'utf16le').toString('base64')];
 }else{
  result.shellPath='/bin/sh';
  result.shellArgs=['-c','"$@"; status=$?; printf "\\n[Lumino] Exit code: %s\\nPress Enter to close this terminal: " "$status"; IFS= read -r _; exit "$status"','lumino',exe,...args];
 }
 return result;
}
module.exports={options};
