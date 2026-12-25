@echo off
setlocal
cd /d "%~dp0"
python scripts\package_vsix.py lumino-syntax-2.6.0.vsix || goto fail
echo VSIX created: %CD%\lumino-syntax-2.6.0.vsix
exit /b 0
:fail
echo Packaging failed. See the error above.
exit /b 1
