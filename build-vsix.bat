@echo off
setlocal
cd /d "%~dp0"
call compile.bat || goto fail
node scripts\test_vscode_single_file.js || goto fail
if exist dist\native-build rmdir /s /q dist\native-build
python scripts\package_vsix.py dist lumino-syntax-2.5.0-rc3.vsix || goto fail
echo VSIX created: %CD%\lumino-syntax-2.5.0-rc3.vsix
pause
exit /b 0
:fail
echo Build failed. See the error above.
pause
exit /b 1
