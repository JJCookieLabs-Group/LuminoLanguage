@echo off
setlocal
cd /d "%~dp0"
if exist "C:\msys64\ucrt64\bin\g++.exe" set "PATH=C:\msys64\ucrt64\bin;%PATH%"
where cmake >nul 2>nul || goto missing
where ninja >nul 2>nul || goto missing
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release || goto fail
cmake --build build || goto fail
ctest --test-dir build --output-on-failure || goto fail
cmake --install build --prefix dist || goto fail
dist\lumino.exe --version
dist\lpm.exe --version
exit /b 0
:missing
echo Install GCC, Boost, CMake and Ninja with MSYS2 UCRT64.
:fail
exit /b 1
