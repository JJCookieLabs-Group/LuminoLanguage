<#
.SYNOPSIS
Install or update LPM only, beside an existing Lumino 2.6.x runtime.
#>
[CmdletBinding()]
param(
    [string]$InstallRoot,
    [string]$OfflineExe,
    [string]$OfflineSha256
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
if ([Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT) { throw 'Windows only.' }
if ($env:PROCESSOR_ARCHITECTURE -ne 'AMD64' -and $env:PROCESSOR_ARCHITEW6432 -ne 'AMD64') { throw 'Windows x64 required.' }
if ([bool]$OfflineExe -ne [bool]$OfflineSha256) { throw 'OfflineExe and OfflineSha256 must be specified together.' }
if (-not $InstallRoot) {
    $cmd = Get-Command lumino.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($cmd) { $InstallRoot = Split-Path -Parent $cmd.Source }
    else { $InstallRoot = Join-Path $env:LOCALAPPDATA 'Lumino' }
}
$InstallRoot = [IO.Path]::GetFullPath($InstallRoot)
$runtime = Join-Path $InstallRoot 'lumino.exe'
$target = Join-Path $InstallRoot 'lpm.exe'
function Assert-Regular([string]$Path) {
    $item = Get-Item -LiteralPath $Path -Force
    if ($item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw "Not a regular file: $Path" }
}
$rootItem = Get-Item -LiteralPath $InstallRoot -Force
if (-not $rootItem.PSIsContainer -or ($rootItem.Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw 'Invalid installation directory.' }
Assert-Regular $runtime
if (Test-Path -LiteralPath $target) { Assert-Regular $target }
$runtimeHash = (Get-FileHash -LiteralPath $runtime -Algorithm SHA256).Hash
$versionLine = (& $runtime --version | Out-String).Trim()
if ($LASTEXITCODE -ne 0 -or $versionLine -notmatch '^Lumino (2\.6\.[0-9]+)(?:\s|$)') { throw "Expected an existing Lumino 2.6.x runtime, got: $versionLine" }
$runtimeVersion = $Matches[1]
$nonce = [Guid]::NewGuid().ToString('N')
$stage = Join-Path $InstallRoot ".lpm-stage-$nonce.exe"
$backup = Join-Path $InstallRoot ".lpm-backup-$nonce.exe"
$hashFile = Join-Path ([IO.Path]::GetTempPath()) "lpm-$nonce.sha256"
$lock = $null
$replaced = $false
$hadOld = Test-Path -LiteralPath $target
try {
    $lock = [IO.File]::Open((Join-Path $InstallRoot '.lpm-update.lock'),[IO.FileMode]::OpenOrCreate,[IO.FileAccess]::Write,[IO.FileShare]::None)
    if ($OfflineExe) {
        Assert-Regular $OfflineExe
        Copy-Item -LiteralPath $OfflineExe -Destination $stage
        $expected = $OfflineSha256.Trim()
        if ($expected -notmatch '^[a-fA-F0-9]{64}$') { throw 'Invalid SHA256.' }
    } else {
        $commit = (Invoke-RestMethod -Uri 'https://api.github.com/repos/JJCookieLabs-Group/LuminoLanguage/commits/lpm-independent-0.3.1' -Headers @{'User-Agent'='Lumino-LPM-installer'}).sha
        if ($commit -notmatch '^[0-9a-f]{40}$') { throw 'Cannot resolve LPM distribution commit.' }
        $base = "https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/$commit/downloads"
        Invoke-WebRequest -UseBasicParsing -Uri "$base/lpm.exe" -OutFile $stage
        Invoke-WebRequest -UseBasicParsing -Uri "$base/lpm.exe.sha256" -OutFile $hashFile
        $checksum = (Get-Content -LiteralPath $hashFile -Raw).Trim()
        if ($checksum -notmatch '^([a-fA-F0-9]{64})\s+lpm\.exe$') { throw 'Invalid LPM checksum manifest.' }
        $expected = $Matches[1]
    }
    if ((Get-FileHash -LiteralPath $stage -Algorithm SHA256).Hash -ine $expected) { throw 'LPM SHA256 mismatch.' }
    $newVersion = (& $stage --version | Out-String).Trim()
    if ($LASTEXITCODE -ne 0 -or $newVersion -notmatch '^LPM 0\.3\.1(?:\s|$)') { throw "Unexpected LPM: $newVersion" }
    $detected = (& $stage --runtime-version | Out-String).Trim()
    if ($LASTEXITCODE -ne 0 -or $detected -ne $runtimeVersion) { throw "LPM runtime detection mismatch: $detected" }
    if ((Get-FileHash -LiteralPath $runtime -Algorithm SHA256).Hash -ne $runtimeHash) { throw 'Runtime changed during update.' }
    if ($hadOld) { [IO.File]::Replace($stage,$target,$backup,$true) }
    else { [IO.File]::Move($stage,$target) }
    $replaced = $true
    $afterVersion = (& $target --version | Out-String).Trim()
    if ($LASTEXITCODE -ne 0 -or $afterVersion -ne $newVersion) { throw 'Installed LPM version check failed.' }
    $afterTarget = (& $target --runtime-version | Out-String).Trim()
    if ($LASTEXITCODE -ne 0 -or $afterTarget -ne $runtimeVersion) { throw 'Installed LPM runtime check failed.' }
    if ((Get-FileHash -LiteralPath $runtime -Algorithm SHA256).Hash -ne $runtimeHash) { throw 'Runtime changed during update.' }
    $replaced = $false
    if (Test-Path -LiteralPath $backup) { Remove-Item -LiteralPath $backup -Force }
    Write-Host "[OK] $afterVersion; Lumino $runtimeVersion unchanged."
} catch {
    if ($replaced) {
        if ($hadOld -and (Test-Path -LiteralPath $backup)) { [IO.File]::Replace($backup,$target,$null,$true) }
        elseif (-not $hadOld -and (Test-Path -LiteralPath $target)) { Remove-Item -LiteralPath $target -Force }
    }
    throw
} finally {
    if ($lock) { $lock.Dispose() }
    foreach ($path in @($stage,$hashFile)) {
        if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path -Force }
    }
}
