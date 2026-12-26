@echo off
setlocal
cd /d "%~dp0"
python -m pip install pyinstaller
if errorlevel 1 goto fail
python -m PyInstaller --noconfirm --clean --onefile --console --name lumino --icon lumino.ico --add-data "modules;modules" --add-data "LANGUAGE.md;." --add-data "docs/packages/FILEMGR.md;." lumino.py
if errorlevel 1 goto fail
echo Built dist\lumino.exe
pause
exit /b 0
:fail
echo Build failed.
pause
exit /b 1
