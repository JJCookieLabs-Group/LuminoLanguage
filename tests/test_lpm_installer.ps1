param([Parameter(Mandatory=$true)][string]$NewLpm,[Parameter(Mandatory=$true)][string]$RuntimeRoot)
$ErrorActionPreference='Stop'
$root = Join-Path ([IO.Path]::GetTempPath()) ('lpm-update-test-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath $RuntimeRoot -Destination $root -Recurse
try {
    $packageDir = Join-Path $root 'packages\ext\SentinelPackage'
    New-Item -ItemType Directory -Path $packageDir -Force | Out-Null
    'preserve this package' | Set-Content -LiteralPath (Join-Path $packageDir 'sentinel.txt')
    function Snapshot {
        $map=@{}
        Get-ChildItem -LiteralPath $root -File -Recurse | ForEach-Object {
            $rel=$_.FullName.Substring($root.Length+1)
            if ($rel -ne 'lpm.exe' -and $rel -ne '.lpm-update.lock') {
                $map[$rel]=(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash
            }
        }
        return $map
    }
    function Assert-Same($before,$after) {
        if ($before.Count -ne $after.Count) { throw 'Unexpected file addition/removal' }
        foreach ($key in $before.Keys) { if (!$after.ContainsKey($key) -or $before[$key] -ne $after[$key]) { throw "Changed $key" } }
    }
    $before=Snapshot
    $oldLpmHash=(Get-FileHash -LiteralPath (Join-Path $root 'lpm.exe') -Algorithm SHA256).Hash
    $failed=$false
    try { & "$PSScriptRoot/../scripts/install-lpm.ps1" -InstallRoot $root -OfflineExe $NewLpm -OfflineSha256 ('0'*64) } catch { $failed=$true }
    if (!$failed) { throw 'Bad checksum unexpectedly accepted' }
    if ((Get-FileHash -LiteralPath (Join-Path $root 'lpm.exe') -Algorithm SHA256).Hash -ne $oldLpmHash) { throw 'Bad checksum changed old LPM' }
    Assert-Same $before (Snapshot)
    $hash=(Get-FileHash -LiteralPath $NewLpm -Algorithm SHA256).Hash
    & "$PSScriptRoot/../scripts/install-lpm.ps1" -InstallRoot $root -OfflineExe $NewLpm -OfflineSha256 $hash
    Assert-Same $before (Snapshot)
    if ((Get-FileHash -LiteralPath (Join-Path $root 'lpm.exe') -Algorithm SHA256).Hash -ne $hash) { throw 'Wrong new LPM' }
    & "$PSScriptRoot/../scripts/install-lpm.ps1" -InstallRoot $root -OfflineExe $NewLpm -OfflineSha256 $hash
    Assert-Same $before (Snapshot)
    'LPM_INSTALLER_OK'
} finally { Remove-Item -LiteralPath $root -Force -Recurse }
