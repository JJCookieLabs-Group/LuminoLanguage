param([Parameter(Mandatory=$true)][string]$Zip)
$ErrorActionPreference='Stop'
$root=Join-Path ([IO.Path]::GetTempPath()) ('lumino-test-' + [Guid]::NewGuid().ToString('N'))
$dest=Join-Path $root 'runtime root'
try {
    [IO.Directory]::CreateDirectory((Join-Path $dest 'packages\ext\existing')) | Out-Null
    $marker=Join-Path $dest 'packages\ext\existing\preserve.txt'
    Set-Content -LiteralPath $marker -Value 'preserve'
    $oldPath=[Environment]::GetEnvironmentVariable('Path','User')
    $oldProcessPath=$env:Path
    & "$PSScriptRoot\..\install-runtime.ps1" -InstallRoot $dest -NoPath -OfflineZip $Zip -OfflineSha256 "$Zip.sha256"
    if ((Get-Content -LiteralPath $marker -Raw).Trim() -ne 'preserve') { throw 'Existing package was not preserved.' }
    if ([Environment]::GetEnvironmentVariable('Path','User') -ne $oldPath -or $env:Path -ne $oldProcessPath) { throw 'NoPath unexpectedly modified PATH.' }
    $smoke=Join-Path $root 'smoke.lmno'
    Set-Content -LiteralPath $smoke -Encoding ASCII -Value "addm //Console//`nConsole.init()`nConsole.println(42)"
    $result=(& (Join-Path $dest 'lumino.exe') $smoke | Out-String).Trim()
    if ($LASTEXITCODE -ne 0 -or $result -ne '42') { throw "Installed runtime smoke failed: $result" }
    & (Join-Path $dest 'lpm.exe') list --int
    if ($LASTEXITCODE -ne 0) { throw 'Installed LPM smoke failed.' }
    $before=(Get-FileHash -LiteralPath (Join-Path $dest 'lumino.exe')).Hash
    $bad=Join-Path $root 'bad.sha256'
    Set-Content -LiteralPath $bad -Value (('0'*64)+'  lumino-runtime-windows-x64.zip') -Encoding ASCII
    $rejected=$false
    try { & "$PSScriptRoot\..\install-runtime.ps1" -InstallRoot $dest -NoPath -OfflineZip $Zip -OfflineSha256 $bad } catch { $rejected=$true }
    if (-not $rejected) { throw 'Bad checksum was not rejected.' }
    if ((Get-FileHash -LiteralPath (Join-Path $dest 'lumino.exe')).Hash -ne $before -or -not (Test-Path -LiteralPath $marker)) { throw 'Bad checksum changed existing installation.' }
    Write-Host 'RUNTIME_INSTALLER_OK: test install, LPM, preserved package, no PATH edit and invalid checksum rollback.'
} finally { if (Test-Path -LiteralPath $root) { Remove-Item -LiteralPath $root -Recurse -Force } }
