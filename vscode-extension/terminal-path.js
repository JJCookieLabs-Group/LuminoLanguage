'use strict';
const fs = require('node:fs');
const path = require('node:path');
const cp = require('node:child_process');
// Only the installed extension directory is allowed, never a workspace setting.
function bundledDirectory(root) {
  const dir = path.join(root, 'runtime', 'windows-x64');
  for (const name of ['lumino.exe','lpm.exe','libstdc++-6.dll','libgcc_s_seh-1.dll','libwinpthread-1.dll']) {
    if (!fs.statSync(path.join(dir,name), {throwIfNoEntry:false})?.isFile()) throw Error('Bundled runtime is incomplete: '+name);
  }
  if (/[;\r\n]/.test(dir)) throw Error('Runtime path contains an invalid PATH separator.');
  return dir;
}
const script = String.raw`
$ErrorActionPreference = 'Stop'
$dir = $env:LUMINO_VSIX_PATH_TARGET
$remove = $env:LUMINO_VSIX_PATH_ACTION -eq 'remove'
$mutex = [Threading.Mutex]::new($false, ('Local\JJCookieLabs.Lumino.Path.' + [Security.Principal.WindowsIdentity]::GetCurrent().User.Value))
$locked = $false
$envKey = $null
$state = $null
try {
  try { $locked = $mutex.WaitOne(10000) } catch [Threading.AbandonedMutexException] { $locked = $true }
  if (-not $locked) { throw 'Another Lumino PATH operation is running.' }
  $envKey = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey('Environment')
  $state = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey('Software\JJCookieLabs\LuminoVSCode')
  $old = [string]$state.GetValue('ManagedPath', '')
  $raw = $envKey.GetValue('Path', $null, [Microsoft.Win32.RegistryValueOptions]::DoNotExpandEnvironmentNames)
  if ($null -eq $raw) { $raw = ''; $kind = [Microsoft.Win32.RegistryValueKind]::ExpandString }
  else { $kind = $envKey.GetValueKind('Path') }
  if ($kind -ne [Microsoft.Win32.RegistryValueKind]::String -and $kind -ne [Microsoft.Win32.RegistryValueKind]::ExpandString) { throw 'Unsupported user PATH registry type.' }
  function SamePath([string]$a,[string]$b) {
    return [string]::Equals($a.Trim().Trim('"').TrimEnd([char[]]'\/'), $b.Trim().Trim('"').TrimEnd([char[]]'\/'), [StringComparison]::OrdinalIgnoreCase)
  }
  $parts = @(); if ($raw.Length -gt 0) { $parts = @($raw.Split(';')) }
  # Remove only the previous entry actually inserted by this extension.
  $kept = @($parts | Where-Object { -not ($old -and (SamePath $_ $old)) })
  $owned = ''
  if (-not $remove) {
    $exists = @($kept | Where-Object { SamePath ([Environment]::ExpandEnvironmentVariables($_)) $dir }).Count -gt 0
    if (-not $exists) { $kept = @($dir) + $kept; $owned = $dir }
  }
  $next = $kept -join ';'
  if ($next.Length -gt 32767) { throw 'User PATH is too long.' }
  if ($next -cne $raw) { $envKey.SetValue('Path', $next, $kind) }
  if ($owned) { $state.SetValue('ManagedPath', $owned, [Microsoft.Win32.RegistryValueKind]::String) }
  else { $state.DeleteValue('ManagedPath', $false) }
  if ($next -cne $raw) {
    try {
      Add-Type -Namespace Lumino -Name EnvironmentNotice -MemberDefinition @'
[System.Runtime.InteropServices.DllImport("user32.dll", CharSet=System.Runtime.InteropServices.CharSet.Unicode, SetLastError=true)]
public static extern System.IntPtr SendMessageTimeout(System.IntPtr hWnd, uint msg, System.UIntPtr wParam, string lParam, uint flags, uint timeout, out System.UIntPtr result);
'@
      $result = [UIntPtr]::Zero
      [void][Lumino.EnvironmentNotice]::SendMessageTimeout([IntPtr]0xffff,0x1a,[UIntPtr]::Zero,'Environment',2,1000,[ref]$result)
    } catch { [Console]::Error.WriteLine('PATH saved; environment notification failed: '+$_.Exception.Message) }
    [Console]::WriteLine('changed')
  } else { [Console]::WriteLine('unchanged') }
} finally {
  if ($state) { $state.Dispose() }; if ($envKey) { $envKey.Dispose() }
  if ($locked) { $mutex.ReleaseMutex() }; $mutex.Dispose()
}
`;
function update(root, remove=false) {
  if(process.platform !== 'win32' || process.arch !== 'x64') return Promise.reject(Error('Automatic PATH setup requires Windows x64.'));
  const target = remove ? '' : bundledDirectory(root);
  const exe = path.join(process.env.SystemRoot || 'C:\\Windows','System32','WindowsPowerShell','v1.0','powershell.exe');
  return new Promise((resolve,reject)=>{
    cp.execFile(exe,['-NoLogo','-NoProfile','-NonInteractive','-EncodedCommand',Buffer.from(script,'utf16le').toString('base64')],{windowsHide:true,timeout:30000,env:{...process.env,LUMINO_VSIX_PATH_TARGET:target,LUMINO_VSIX_PATH_ACTION:remove?'remove':'add'}},(err,stdout,stderr)=>{
      if(err) return reject(Error((stderr||err.message).trim()));
      resolve({changed:stdout.trim()==='changed',target,warning:stderr.trim()});
    });
  });
}
module.exports={bundledDirectory,update,script};
