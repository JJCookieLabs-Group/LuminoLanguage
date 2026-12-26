# Lumino 2.4.4 — native development snapshot

> Historical source snapshot for the `native-2.4.4-lvm` branch; not a current release or a stability guarantee. Some original build and API notes below retain the earlier 2.3-dev3 development label.

`Lumino` · `C++17` · `Historical branch` · `.lmno` · `LVM` · `LVS` · `LPM`

[Language reference](LANGUAGE.md) · [Package manager](LPM.md) · [Examples](examples/) · [Changelog](CHANGELOG.md)

## Downloads

- **[Download this historical source snapshot (.zip)](https://github.com/JJCookieLabs-Group/LuminoLanguage/archive/3efa6fd00e86c2e92befded1fe9775f8f4125126.zip)** — pinned to the original source commit; build instructions below.
- [Official Lumino website and current downloads](https://luminolanguage.github.io/) · [Windows runtime installer](https://luminolanguage.github.io/installer.ps1) — newer version, separate from this branch.
- [GitHub Actions](https://github.com/JJCookieLabs-Group/LuminoLanguage/actions) — historical build status; artifacts can expire.

## Package documentation

[API.md](docs/packages/API.md) · [FILEMGR.md](docs/packages/FILEMGR.md) · [OS.md](docs/packages/OS.md) · [SMANIP.md](docs/packages/SMANIP.md) · [RESCON.md](docs/packages/RESCON.md) · [WEBSITE.md](docs/packages/WEBSITE.md) · [LGUI.md](docs/packages/LGUI.md)

## Historical usage and build notes

The original branch documentation follows. Historical version labels, CI claims and feature limitations reflect the original snapshot, not fresh validation.

Experimental C++17 port of Lumino 2.2. The engine is native code: it does not embed, invoke or require Python. Boost.Multiprecision is header-only and used for arbitrary precision integers. Windows uses shared GCC runtime DLLs alongside lumino.exe for native plug-in compatibility. Keep these files together.

## Windows (MSYS2 UCRT64)

In the UCRT64 terminal, install the build tools once:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-binutils mingw-w64-ucrt-x86_64-boost mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja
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

The 15 core/LPM/OS CTest checks need no Python. A sixteenth integration test runs when a development Python interpreter is present. `tests/test_native.py` contains a separate, optional 35-test development harness; only that harness needs Python.

## Lumino Package Manager (LPM 0.2 development preview)

LPM is a native C++17 executable, independent of Python. The official package registry is intended to be `LuminoLanguage/LuminoPackageRegistry`. See [LPM.md](LPM.md) for the format, commands, local testing and publishing procedure. The public registry supplies source packages. Package compatibility remains `2.3-dev1` in the manifest to preserve installed packages. The engine now checks installed packages after project-local modules. On Linux, building LPM requires pkg-config, libcurl development headers (7.85+) and OpenSSL development headers.

## GitHub Actions

The included `.github/workflows/native-windows.yml` builds, tests and uploads `Lumino-2.3-dev3-LPM-0.2-windows-x64`. Add these files to a separate native-development repository or branch, then open Actions → Lumino Native Windows → Run workflow (the workflow must be present on the default branch for manual dispatch). A qualifying push also triggers a build. On a successful run, download the artifact. The new web build is validated by CI on Windows; see Actions for its actual status.

## Status

Implemented core types, big integers, control flow, tuple arguments, classes, interpolation, REPL and seven built-in modules: lumlan, math, random, time, filemgr, OS and smanip; lumWebsite is an installable native plug-in. Delayed initialization and selective imports are supported, with limitations described in NATIVE.md.

## lumWebsite

Install the matching native package with `lpm install lumWebsite` once published, or install the `.lmpkg` from the build artifact directly. Native web components, local HTTP, server-side button callbacks and the 25 API client method names are available. See [WEBSITE.md](docs/packages/WEBSITE.md), [API.md](docs/packages/API.md) and `examples/httpserver.lmno`. No Python runtime is needed. Exported HTML is static; local callbacks work only while the server is running.

**Not yet complete:** full 2.2 behavioral parity, automatic cookies, general named arguments, custom HTTP server API routes, and VS Code native packaging. This is a development preview.

## Native packages and OS

See [NATIVE-SDK.md](NATIVE-SDK.md) for the private C++17 preview ABI and [OS.md](docs/packages/OS.md) for Python-inspired system functions. Native packages execute with user privileges. Use matched builds only.

See [SMANIP.md](docs/packages/SMANIP.md) for the built-in string manipulation namespace.

---

**Tags:** `lumino` · `programming-language` · `historical` · `package-manager` · `cpp17` · `native-runtime` · `bytecode-vm`
