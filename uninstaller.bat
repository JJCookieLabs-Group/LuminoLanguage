@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "LLE_UNINSTALL_ROOT=%~dp0"
set "PS_EXE=%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe"

if not exist "%LLE_UNINSTALL_ROOT%studio\editor.cpp" (
    echo ERROR: Run this script from the LLE repository.
    exit /b 1
)
if not exist "%LLE_UNINSTALL_ROOT%compile.bat" (
    echo ERROR: LLE compile.bat was not found.
    exit /b 1
)

echo Lumino Studio 2.0 LLE - Uninstaller
echo.
echo Close Lumino Studio, Lumino and LPM before continuing.
echo The following generated directories will be removed:
echo   "%LLE_UNINSTALL_ROOT%dist"
echo   "%LLE_UNINSTALL_ROOT%build-cxx23"
echo.
echo WARNING: Back up any personal programs and external packages stored
echo inside these directories. Their contents will be deleted.
echo The Git repository, source files, Git and MSYS2 will be kept.
echo.
choice /C YN /N /M "Uninstall Lumino LLE [Y/N]? "
if not "%ERRORLEVEL%"=="1" (
    echo Cancelled.
    exit /b 0
)

rem Reject redirected directories before deleting any generated files.
"%PS_EXE%" -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; function Check-Tree($p) { if (Test-Path -LiteralPath $p) { $item=Get-Item -LiteralPath $p -Force; if (-not $item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw ('Unsafe directory: ' + $p) }; foreach ($child in (Get-ChildItem -LiteralPath $p -Force)) { if ($child.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw ('Reparse point: ' + $child.FullName) }; if ($child.PSIsContainer) { Check-Tree $child.FullName } } } }; Check-Tree (Join-Path $env:LLE_UNINSTALL_ROOT 'dist'); Check-Tree (Join-Path $env:LLE_UNINSTALL_ROOT 'build-cxx23')"
if errorlevel 1 goto failed

rem Remove only this copy's optional Open With association.
"%PS_EXE%" -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "%LLE_UNINSTALL_ROOT%studio\Register-LuminoFile.ps1" -Remove -InstallDirectory "%LLE_UNINSTALL_ROOT%dist"
if errorlevel 1 goto failed

pushd "%LLE_UNINSTALL_ROOT%"
if errorlevel 1 goto failed
if exist "dist\" rd /s /q "dist"
if exist "dist\" (
    popd
    goto failed
)
if exist "build-cxx23\" rd /s /q "build-cxx23"
if exist "build-cxx23\" (
    popd
    goto failed
)
popd

rem Remove ONLY this installation's PATH entry and matching shortcuts.
"%PS_EXE%" -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; $dist=[IO.Path]::GetFullPath((Join-Path $env:LLE_UNINSTALL_ROOT 'dist')).TrimEnd('\'); $path=[Environment]::GetEnvironmentVariable('Path','User'); if ($null -ne $path) { $entries=$path.Split(';'); $keep=@($entries | Where-Object { [Environment]::ExpandEnvironmentVariables($_.Trim().Trim([char]34)).TrimEnd('\') -ine $dist }); if ($keep.Count -ne $entries.Count) { [Environment]::SetEnvironmentVariable('Path',($keep -join ';'),'User') } }; $exe=Join-Path $dist 'LuminoStudio.exe'; $shell=New-Object -ComObject WScript.Shell; foreach ($folder in @([Environment]::GetFolderPath('Programs'),[Environment]::GetFolderPath('Desktop'))) { if ($folder) { foreach ($name in @('Lumino Studio 2.0.lnk','Lumino Studio 2.0 (LLE).lnk')) { $link=Join-Path $folder $name; if (Test-Path -LiteralPath $link -PathType Leaf) { if ($shell.CreateShortcut($link).TargetPath -ieq $exe) { Remove-Item -LiteralPath $link -Force } } } } }"
if errorlevel 1 goto failed

echo.
echo Lumino LLE has been uninstalled.
echo The source repository is still available for future compilation.
echo Open a new terminal to refresh your PATH.
exit /b 0

:failed
echo.
echo ERROR: Uninstallation did not complete.
echo Check the errors above, close running Lumino processes and try again.
exit /b 1
