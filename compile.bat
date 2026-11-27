@echo off
setlocal
cd /d "%~dp0"
python -m pip install pyinstaller
if errorlevel 1 goto fail
python -m PyInstaller --noconfirm --clean --onefile --name lumino --icon lumino.ico --add-data "modules;modules" lumino.py
if errorlevel 1 goto fail
echo Built dist\lumino.exe
pause
exit /b 0
:fail
echo Build failed.
pause
exit /b 1
