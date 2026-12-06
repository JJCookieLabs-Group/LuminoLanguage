# Lumino 2.3-dev1 — Native Engine

Experimental C++17 port of Lumino 2.2. The engine is native code: it does not embed, invoke or require Python. Boost.Multiprecision is header-only and used for arbitrary precision integers. The Windows build uses static MinGW runtime linking; the operating system's own DLLs are still required.

## Windows (MSYS2 UCRT64)

In the UCRT64 terminal, install the build tools once:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-binutils mingw-w64-ucrt-x86_64-boost
```

Then from PowerShell in this directory:

```powershell
.\compile.bat
.\dist\lumino.exe --version
.\dist\lumino.exe examples\test.lmno
.\dist\lumino.exe
```

No Python is used by these commands. The standard modules are built into the native executable. Keep LANGUAGE.md beside the executable if you want to use the `docs` command. Custom .lmno modules can live beside your source program or in its modules/ directory.

## CMake and native tests

Install CMake and Ninja (in UCRT64, packages `mingw-w64-ucrt-x86_64-cmake` and `mingw-w64-ucrt-x86_64-ninja`). Run `test.bat`, or on Linux:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix dist
```

The 13 CTest checks need no Python. `tests/test_native.py` contains a separate, optional 35-test development harness; only that harness needs Python. A Linux x86-64 binary is included as `lumino-linux`; run `chmod +x lumino-linux` if needed. It is not a Windows EXE.

## GitHub Actions

The included `.github/workflows/native-windows.yml` builds, tests and uploads `Lumino-2.3-dev1-windows-x64`. Add these files to a separate native-development repository or branch, then open Actions → Lumino Native Windows → Run workflow (the workflow must be present on the default branch for manual dispatch). A qualifying push also triggers a build. On a successful run, download the artifact. This workflow has not yet been executed; no GitHub files were changed by preparing this archive.

## Status

Implemented core types, big integers, control flow, tuple arguments, classes, interpolation, REPL and five built-in modules: lumlan, math, random, time and filemgr. Delayed initialization and selective imports are supported, with limitations described in NATIVE.md.

**Not yet ported:** lumWebsite, browser callbacks, HTTP server and API client, general named/typed call arguments from 2.2. This is a development preview, not a fully compatible replacement for Lumino 2.2. Keep the 2.2 installation for web projects. Windows compilation and the VS Code native extension remain unverified/not delivered.
