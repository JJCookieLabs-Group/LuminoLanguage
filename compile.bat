@echo off
setlocal
cd /d "%~dp0"
if exist "C:\msys64\ucrt64\bin\g++.exe" set "PATH=C:\msys64\ucrt64\bin;%PATH%"
where g++ >nul 2>nul || goto missing
where windres >nul 2>nul || goto missing
if not exist dist mkdir dist
windres lumino.rc -O coff -o dist\lumino-res.o || goto fail
g++ -std=c++17 -O2 -static -pthread lumino.cpp dist\lumino-res.o -o dist\lumino.exe -lws2_32 -lmswsock -lshell32 -lwinhttp || goto fail
g++ -std=c++17 -O2 -static lpm.cpp -o dist\lpm.exe -lwinhttp -lbcrypt || goto fail
del dist\lumino-res.o
copy /Y LANGUAGE.md dist\LANGUAGE.md >nul
copy /Y FILEMGR.md dist\FILEMGR.md >nul
copy /Y WEBSITE.md dist\WEBSITE.md >nul
copy /Y API.md dist\API.md >nul
copy /Y LPM.md dist\LPM.md >nul
dist\lumino.exe --version
dist\lpm.exe --version
echo Built dist\lumino.exe and dist\lpm.exe. No Python required.
exit /b 0
:missing
echo In MSYS2 UCRT64 install:
echo pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-binutils mingw-w64-ucrt-x86_64-boost
exit /b 1
:fail
echo Build failed. Verify GCC, windres and Boost are installed.
exit /b 1
