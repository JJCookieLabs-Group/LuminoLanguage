@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0"
if not defined MSYS2_ROOT set "MSYS2_ROOT=C:\msys64"
set "UCRT=%MSYS2_ROOT%\ucrt64"
set "UCRT_CMAKE=%UCRT:\=/%"
set "PATH=%UCRT%\bin;%PATH%"
if not exist "%UCRT%\bin\cmake.exe" exit /b 1
cmake -S . -B build-cxx23 -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON "-DCMAKE_CXX_COMPILER:FILEPATH=%UCRT_CMAKE%/bin/g++.exe" "-DCMAKE_RC_COMPILER:FILEPATH=%UCRT_CMAKE%/bin/windres.exe" "-DCMAKE_MAKE_PROGRAM:FILEPATH=%UCRT_CMAKE%/bin/ninja.exe" "-DCMAKE_PREFIX_PATH:PATH=%UCRT_CMAKE%" || exit /b 1
cmake --build build-cxx23 --parallel 1 || exit /b 1
ctest --test-dir build-cxx23 --output-on-failure || exit /b 1
cmake --install build-cxx23 --prefix dist || exit /b 1
dist\lumino.exe --version || exit /b 1
dist\lpm.exe --version || exit /b 1
if not exist "dist\LuminoStudio.exe" (
    echo ERROR: Lumino Studio was not installed.
    exit /b 1
)
echo Build complete: dist\LuminoStudio.exe
exit /b 0
