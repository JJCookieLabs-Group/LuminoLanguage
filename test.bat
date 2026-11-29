@echo off
cd /d "%~dp0"
python lumino.py examples\test.lmno
if errorlevel 1 exit /b 1
python lumino.py examples\modules.lmno
if errorlevel 1 exit /b 1
python lumino.py examples\interpolation.lmno
if errorlevel 1 exit /b 1
pause
