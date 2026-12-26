# Installs only the separately published Lumino/LPM Windows x64 runtime.
[CmdletBinding()]
param(
    [string]$InstallRoot = (Join-Path $env:LOCALAPPDATA 'Lumino'),
    [switch]$NoPath,
    [string]$OfflineZip,
    [string]$OfflineSha256
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
if ([Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT) { throw 'This installer requires Windows.' }
if ($env:PROCESSOR_ARCHITECTURE -ne 'AMD64' -and $env:PROCESSOR_ARCHITEW6432 -ne 'AMD64') { throw 'This runtime requires Windows x64.' }
if ([bool]$OfflineZip -ne [bool]$OfflineSha256) { throw 'OfflineZip and OfflineSha256 must be supplied together.' }
$InstallRoot = [IO.Path]::GetFullPath($InstallRoot).TrimEnd('\')
$parent = [IO.Path]::GetDirectoryName($InstallRoot)
if ([string]::IsNullOrWhiteSpace($parent) -or $InstallRoot -eq [IO.Path]::GetPathRoot($InstallRoot).TrimEnd('\')) { throw 'Choose a non-root installation directory.' }
[IO.Directory]::CreateDirectory($parent) | Out-Null
$leaf = [IO.Path]::GetFileName($InstallRoot)
$nonce = [Guid]::NewGuid().ToString('N')
$stage = Join-Path $parent ('.' + $leaf + '.stage-' + $nonce)
$backup = Join-Path $parent ('.' + $leaf + '.backup-' + $nonce)
$tempRoot = Join-Path ([IO.Path]::GetTempPath()) ('lumino-install-' + $nonce)
$lockPath = Join-Path $parent ('.' + $leaf + '.install.lock')
$lock = $null
$oldMoved = $false
$newMoved = $false
$pathChanged = $false
$processChanged = $false
$complete = $false
$oldUserPath = [Environment]::GetEnvironmentVariable('Path','User')
$oldProcessPath = $env:Path
$required = @('lumino.exe','lpm.exe','libstdc++-6.dll','libgcc_s_seh-1.dll','libwinpthread-1.dll')

function Assert-NoReparse([string]$Path) {
    $item = Get-Item -LiteralPath $Path -Force
    if (($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) { throw "Refusing reparse point: $Path" }
}
function Copy-Existing([string]$From,[string]$To) {
    Assert-NoReparse $From
    [IO.Directory]::CreateDirectory($To) | Out-Null
    foreach ($item in Get-ChildItem -LiteralPath $From -Force) {
        Assert-NoReparse $item.FullName
        $dest = Join-Path $To $item.Name
        if ($item.PSIsContainer) { Copy-Existing $item.FullName $dest }
        else { [IO.File]::Copy($item.FullName,$dest,$true) }
    }
}
function New-Path([string]$Prior,[string]$Entry) {
    $clean = $Entry.TrimEnd('\')
    $parts = @()
    foreach ($part in ($Prior -split ';')) {
        if ([string]::IsNullOrWhiteSpace($part)) { continue }
        $normalized = [Environment]::ExpandEnvironmentVariables($part.Trim().Trim('"')).TrimEnd('\')
        try { $normalized = [IO.Path]::GetFullPath($normalized).TrimEnd('\') } catch {}
        if (-not [string]::Equals($normalized,$clean,[StringComparison]::OrdinalIgnoreCase)) { $parts += $part }
    }
    return (@($Entry) + $parts) -join ';'
}
function Verify-Runtime([string]$Root) {
    foreach ($name in $required) {
        if (-not [IO.File]::Exists((Join-Path $Root $name))) { throw "Missing runtime file: $name" }
    }
    if (-not [IO.Directory]::Exists((Join-Path $Root 'packages\int'))) { throw 'Missing internal packages.' }
    $luminoVersion = (& (Join-Path $Root 'lumino.exe') --version | Out-String).Trim()
    if ($LASTEXITCODE -ne 0 -or $luminoVersion -notmatch '^Lumino 2\.6\.0(?:\s|$)') { throw "Unexpected Lumino runtime: $luminoVersion" }
    $lpmVersion = (& (Join-Path $Root 'lpm.exe') --version | Out-String).Trim()
    if ($LASTEXITCODE -ne 0 -or $lpmVersion -notmatch '^LPM\s+0\.[23](?:\.|\s|$)') { throw "Unexpected LPM runtime: $lpmVersion" }
    # LPM 0.3 embeds its exact target engine for version-aware packages.
    # Older 0.2 runtime bundles remain installable during the transition.
    if ($lpmVersion -match '^LPM\s+0\.3(?:\.|\s|$)') {
        $targetVersion = (& (Join-Path $Root 'lpm.exe') --runtime-version | Out-String).Trim()
        if ($LASTEXITCODE -ne 0 -or $targetVersion -ne '2.6.0') { throw "LPM runtime target mismatch: $targetVersion" }
    }
    Write-Host $luminoVersion
    Write-Host $lpmVersion
}

try {
    # Never run two instances targeting the same directory at once.
    $lock = [IO.File]::Open($lockPath,[IO.FileMode]::OpenOrCreate,[IO.FileAccess]::Write,[IO.FileShare]::None)
    [IO.Directory]::CreateDirectory($tempRoot) | Out-Null
    $zip = Join-Path $tempRoot 'lumino-runtime-windows-x64.zip'
    $shaFile = "$zip.sha256"
    if ($OfflineZip) {
        Copy-Item -LiteralPath $OfflineZip -Destination $zip
        Copy-Item -LiteralPath $OfflineSha256 -Destination $shaFile
    } else {
        # Resolve one immutable Git commit; the archive and checksum must
        # belong to exactly the same published revision, even if vsix moves.
        $commit = (Invoke-RestMethod -Uri 'https://api.github.com/repos/JJCookieLabs-Group/LuminoLanguage/commits/vsix' -Headers @{'User-Agent'='Lumino-runtime-installer'}).sha
        if ($commit -notmatch '^[0-9a-f]{40}$') { throw 'Could not resolve the runtime release commit.' }
        $base = "https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/$commit/downloads"
        Invoke-WebRequest -UseBasicParsing -Uri "$base/lumino-runtime-windows-x64.zip" -OutFile $zip
        Invoke-WebRequest -UseBasicParsing -Uri "$base/lumino-runtime-windows-x64.zip.sha256" -OutFile $shaFile
    }
    $checksum = (Get-Content -LiteralPath $shaFile -Raw).Trim()
    if ($checksum -notmatch '^([0-9a-fA-F]{64})\s+lumino-runtime-windows-x64\.zip$') { throw 'Invalid checksum manifest.' }
    $digest = $Matches[1]
    if ((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash -ine $digest) { throw 'Runtime archive checksum mismatch.' }

    [IO.Directory]::CreateDirectory($stage) | Out-Null
    if (Test-Path -LiteralPath $InstallRoot) {
        if (-not (Test-Path -LiteralPath $InstallRoot -PathType Container)) { throw 'Installation path is not a directory.' }
        # Preserve external packages and unrecognized user files. Work only
        # in the staged copy until every runtime check has passed.
        Copy-Existing $InstallRoot $stage
        $oldInt = Join-Path $stage 'packages\int'
        if (Test-Path -LiteralPath $oldInt) { Remove-Item -LiteralPath $oldInt -Recurse -Force }
    }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive = [IO.Compression.ZipFile]::OpenRead($zip)
    try {
        $seen = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
        $total = [long]0
        foreach ($entry in $archive.Entries) {
            $name = $entry.FullName
            if ($name -notin $required -and $name -notlike 'packages/int/*') { throw "Unexpected archive entry: $name" }
            $segments = $name.Split('/')
            foreach ($part in $segments) {
                if ($part -eq '.' -or $part -eq '..' -or [string]::IsNullOrWhiteSpace($part) -or $part -match '[\\:*?"<>|\x00-\x1f]' -or $part.EndsWith('.')) { throw "Unsafe archive entry: $name" }
                if ($part.EndsWith(' ')) { throw "Unsafe archive entry: $name" }
            }
            if (-not $seen.Add($name)) { throw "Duplicate archive entry: $name" }
            $total += $entry.Length
            if ($total -gt 150MB) { throw 'Runtime archive exceeds the extraction limit.' }
            $destination = [IO.Path]::GetFullPath((Join-Path $stage ($name.Replace('/','\'))))
            if (-not $destination.StartsWith($stage + '\',[StringComparison]::OrdinalIgnoreCase)) { throw "Archive path escapes installation: $name" }
            [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($destination)) | Out-Null
            [IO.Compression.ZipFileExtensions]::ExtractToFile($entry,$destination,$true)
        }
        foreach ($name in $required) { if (-not $seen.Contains($name)) { throw "Archive omitted $name" } }
    } finally { $archive.Dispose() }
    [IO.Directory]::CreateDirectory((Join-Path $stage 'packages\ext')) | Out-Null
    Verify-Runtime $stage
    if (Test-Path -LiteralPath $InstallRoot) {
        [IO.Directory]::Move($InstallRoot,$backup)
        $oldMoved = $true
    }
    [IO.Directory]::Move($stage,$InstallRoot)
    $newMoved = $true
    Verify-Runtime $InstallRoot
    if (-not $NoPath) {
        $newUserPath = New-Path $oldUserPath $InstallRoot
        if ($newUserPath.Length -gt 32767) { throw 'User PATH is too long to update safely.' }
        $pathChanged = $true
        [Environment]::SetEnvironmentVariable('Path',$newUserPath,'User')
        $processChanged = $true
        $env:Path = New-Path $oldProcessPath $InstallRoot
    }
    $complete = $true
    Write-Host "Lumino and LPM installed: $InstallRoot"
    if (-not $NoPath) { Write-Host 'Open a new terminal to use lumino and lpm from PATH.' }
} catch {
    $original = $_
    # Roll back a failed directory swap or PATH change.
    try {
        if ($pathChanged) { [Environment]::SetEnvironmentVariable('Path',$oldUserPath,'User') }
    } catch { Write-Warning "User PATH rollback failed: $_" }
    if ($processChanged) { $env:Path = $oldProcessPath }
    try {
        if ($newMoved -and (Test-Path -LiteralPath $InstallRoot)) { Remove-Item -LiteralPath $InstallRoot -Recurse -Force }
        if ($oldMoved -and (Test-Path -LiteralPath $backup)) { [IO.Directory]::Move($backup,$InstallRoot) }
    } catch { Write-Warning "Rollback could not finish. Previous files may be in $backup. Error: $_" }
    throw $original
} finally {
    foreach ($p in @($tempRoot,$stage)) { if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Recurse -Force -ErrorAction SilentlyContinue } }
    if ($complete -and (Test-Path -LiteralPath $backup)) {
        Remove-Item -LiteralPath $backup -Recurse -Force -ErrorAction SilentlyContinue
        if (Test-Path -LiteralPath $backup) { Write-Warning "Previous installation backup remains: $backup" }
    }
    if ($null -ne $lock) { $lock.Dispose(); Remove-Item -LiteralPath $lockPath -Force -ErrorAction SilentlyContinue }
}
