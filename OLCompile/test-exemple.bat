@echo off
setlocal
cd /d "%~dp0"
if exist "dist\hello.exe" (
  echo dist\hello.exe existe deja. Supprime-le ou utilise un autre nom pour refaire le test.
  pause
  exit /b 1
)
OLCompile.exe examples\hello.lmno --onefile
if errorlevel 1 goto failed
dist\hello.exe
if errorlevel 1 goto failed
echo Test OK
pause
exit /b 0
:failed
echo Test echoue.
pause
exit /b 1
