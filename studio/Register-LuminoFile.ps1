# Optional, per-user registration. Does NOT change the default .lmno app.
[CmdletBinding()]
param([switch]$Remove,[string]$InstallDirectory=$PSScriptRoot)
$ErrorActionPreference='Stop'
$root=[IO.Path]::GetFullPath($InstallDirectory)
$exe=Join-Path $root 'LuminoStudio.exe'
$icon=Join-Path $root 'fichier-lmno.ico'
$progId='JJCookieLabs.LuminoStudio.LMNO'
$classes='HKCU:\Software\Classes'
$prog=Join-Path $classes $progId
$open=Join-Path $prog 'shell\open\command'
$with=Join-Path $classes '.lmno\OpenWithProgids'
$cmd='"'+$exe+'" "%1"'
function Ensure-Key([string]$Path) {
    if (!(Test-Path -LiteralPath $Path)) { New-Item -Path $Path -Force | Out-Null }
}
if ($Remove) {
    # Never remove a registration belonging to a different portable copy.
    if (!(Test-Path -LiteralPath $open) -or (Get-Item -LiteralPath $open).GetValue('') -ine $cmd) { return }
    if (Test-Path -LiteralPath $with) {
        $key=[Microsoft.Win32.Registry]::CurrentUser.OpenSubKey('Software\Classes\.lmno\OpenWithProgids',$true)
        if ($null -eq $key) { throw 'Cannot open the current-user Open With registry key for writing.' }
        try { $key.DeleteValue($progId,$false) } finally { $key.Close() }
    }
    Remove-Item -LiteralPath $prog -Recurse -Force
    Write-Output 'Removed Lumino Studio Open With registration for this installation.'
} else {
    if (!(Test-Path -LiteralPath $exe -PathType Leaf) -or !(Test-Path -LiteralPath $icon -PathType Leaf)) {
        throw 'Run this script from the compiled dist directory (LuminoStudio.exe and fichier-lmno.ico required).'
    }
    Ensure-Key $prog
    Set-Item -LiteralPath $prog -Value 'Lumino source file (Lumino Studio)'
    Ensure-Key (Join-Path $prog 'DefaultIcon')
    Set-Item -LiteralPath (Join-Path $prog 'DefaultIcon') -Value ('"'+$icon+'",0')
    Ensure-Key $open
    Set-Item -LiteralPath $open -Value $cmd
    Ensure-Key $with
    $key=[Microsoft.Win32.Registry]::CurrentUser.OpenSubKey('Software\Classes\.lmno\OpenWithProgids',$true)
        if ($null -eq $key) { throw 'Cannot open the current-user Open With registry key for writing.' }
    try { $key.SetValue($progId,[byte[]]@(),[Microsoft.Win32.RegistryValueKind]::None) } finally { $key.Close() }
    Write-Output 'Lumino Studio registered. Choose Lumino Studio in Open with to use its file icon; your default app was not changed.'
}
# Refresh Explorer associations without restarting Windows.
if (-not ('LuminoStudio.ShellNotify' -as [type])) {
Add-Type -Namespace LuminoStudio -Name ShellNotify -MemberDefinition @'
[System.Runtime.InteropServices.DllImport("shell32.dll")]
public static extern void SHChangeNotify(uint eventId, uint flags, System.IntPtr item1, System.IntPtr item2);
'@
}
[LuminoStudio.ShellNotify]::SHChangeNotify(0x08000000,0,[IntPtr]::Zero,[IntPtr]::Zero)
