<p align="center">
  <img src="vscode-extension/images/logo.png" alt="Lumino logo" width="104">
</p>
<h1 align="center">Lumino 2.5.13</h1>
<p align="center"><strong>Compact UTF-8 indexing and LPM routing</strong> · historical native engine branch</p>
<p align="center">
  <img alt="Engine 2.5.13" src="https://img.shields.io/badge/engine-2.5.13-2457A7">
  <img alt="Historical branch" src="https://img.shields.io/badge/channel-historical-64748B">
  <img alt="C++23" src="https://img.shields.io/badge/runtime-C%2B%2B23-2457A7">
  <img alt="LPM 0.3" src="https://img.shields.io/badge/LPM-0.3-64748B">
</p>
<p align="center">
  <a href="https://luminolanguage.github.io/">Website</a> ·
  <a href="#downloads">Downloads</a> ·
  <a href="#documentation">Documentation</a> ·
  <a href="https://github.com/JJCookieLabs-Group/LuminoLanguage/tree/main">Current stable branch</a>
</p>

Lumino is a native, typed scripting language with arbitrary-precision integers, collections, functions, classes and explicit modules. Its C++23 implementation runs bytecode in the Lumino Virtual Machine (LVM), without a Python interpreter.

## This version

**Engine 2.5.13** · **VS Code extension 2.5.13** · **LPM 0.3**

Two-bit UTF-8 group widths and 64-group checkpoints, with fallback for malformed byte groups. LPM 0.3 introduces version-aware compatibility routing; see [LPR routing](LPR_ROUTING.md).

This is a historical development snapshot, not the current stable release. The native VM provides generic and guarded typed execution; it is not a JIT or native ahead-of-time compiler.

## Get started

Save a file named `hello.lmno`:

~~~lmno
addm //lumlan//
lumlan.init()
var name:(string)="Lumino"
lumlan.cprint("Hello, \f{name}!\n")
~~~

Run `lumino hello.lmno` with the matching runtime. The [current browser playground](https://luminolanguage.github.io/playground/) is maintained separately and may use newer syntax; it is not a guarantee of 2.5.13 browser compatibility.

## Downloads

| Target | Download |
|---|---|
| This historical engine | [Source ZIP (pinned original snapshot)](https://github.com/JJCookieLabs-Group/LuminoLanguage/archive/ec169c06df3f186b7264500abbc2bfdbffc1cf9e.zip) |
| This historical Windows build | [Branch workflow runs](https://github.com/JJCookieLabs-Group/LuminoLanguage/actions/workflows/native-windows.yml?query=branch%3Anative-2.5.13) — historical artifacts may have expired |
| Current stable 2.6.0, Windows x64 | [Runtime + LPM ZIP](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/316d7f688ef465c206bad6e2eabdffdaeddb8422/downloads/lumino-runtime-windows-x64.zip) |
| Current stable 2.6.0, Windows | [VS Code VSIX](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/316d7f688ef465c206bad6e2eabdffdaeddb8422/downloads/lumino-2.6.0.vsix) |
| Current stable | [Official website](https://luminolanguage.github.io/) · [Installer](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/316d7f688ef465c206bad6e2eabdffdaeddb8422/install-runtime.ps1) |

The last three links refer to the current stable distribution, not this historical engine. Do not mix native modules or runtime components across versions without validating compatibility.

## Build and test

On Windows, install a C++23-capable GCC toolchain (MSYS2 UCRT64), Boost, CMake and Ninja. From the repository root in PowerShell:

~~~powershell
.\compile.bat
.\dist\lumino.exe --version
.\dist\lumino.exe examples\test.lmno
~~~

On Linux, use a C++23 compiler, CMake, Boost and the documented platform dependencies:

~~~bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix dist
~~~

For this version's benchmark harness, see [tests/benchmarks/strings2511.py](tests/benchmarks/strings2511.py). Compare with the matching baseline on the same machine using repeated runs, not unrelated single-run timings. See [native build notes](NATIVE.md).

## Modules and packages

LPM installs source and native packages. Explore the [Lumino Package Registry](https://github.com/LuminoLanguage/LuminoPackageRegistry), and check compatibility before installing. The private ABI identifier of this snapshot begins with `lumino-private-7-clvs-compact-int-cxx23`; platform, architecture, compiler, Boost and C++ runtime versions must also match.

~~~text
lpm --version
lpm search
lpm install PACKAGE_NAME
lpm list
lpm verify
~~~

- Built-in modules include `lumlan`, `math`, `random`, `time`, `filemgr`, `OS`, `smanip` and `rescon`.
- `lumWebsite` and LGUI are external native packages, not bundled browser tools. Native extensions run with the user's privileges; neither the loader nor rescon is a sandbox.
- `rescon` exposes runtime observations, not guaranteed OS-level resource limits.

## Documentation

| Learn | Technical reference |
|---|---|
| [Programming guide (French)](Guide-Lumino.md) | [Language reference](LANGUAGE.md) |
| [Package and module documentation](docs/packages/) | [LVM and values](LVS.md) |
| [Package manager](LPM.md) · [Version-aware routing](LPR_ROUTING.md) | [Native SDK](NATIVE-SDK.md) |
| [VS Code extension source](vscode-extension/) | [Version history](CHANGELOG.md) |
| [Earlier inherited README](docs/history/README-before-docs.md) | [Native build notes](NATIVE.md) |

This documentation-only revision preserves the original runtime sources, binaries and extension package version. Build and CI status must be verified independently.

---

**Tags:** `lumino` · `programming-language` · `historical` · `package-manager` · `cpp23` · `bytecode-vm`
