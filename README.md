# Lumino 2.4.56 — native development snapshot

> Historical source snapshot for the `native-2.4.56-lvm` branch; not a current release or a stability guarantee.

`Lumino` · `C++17` · `Historical branch` · `.lmno` · `LVM` · `LVS` · `LPM`

[Language reference](LANGUAGE.md) · [Programming guide](Guide-Lumino.md) · [Package manager](LPM.md) · [Examples](examples/) · [Changelog](CHANGELOG.md)

## Downloads

- **[Download this historical source snapshot (.zip)](https://github.com/JJCookieLabs-Group/LuminoLanguage/archive/ebdd86534d854b6f3bcc64b58a462ad9bb2a3063.zip)** — pinned to the original source commit; build instructions below.
- [Official Lumino website and current downloads](https://luminolanguage.github.io/) · [Windows runtime installer](https://luminolanguage.github.io/installer.ps1) — newer version, separate from this branch.
- [GitHub Actions](https://github.com/JJCookieLabs-Group/LuminoLanguage/actions) — historical build status; artifacts can expire.

## Package documentation

[API.md](docs/packages/API.md) · [FILEMGR.md](docs/packages/FILEMGR.md) · [OS.md](docs/packages/OS.md) · [SMANIP.md](docs/packages/SMANIP.md) · [RESCON.md](docs/packages/RESCON.md) · [WEBSITE.md](docs/packages/WEBSITE.md) · [LGUI.md](docs/packages/LGUI.md)

## Historical usage and build notes

The original branch documentation follows. Historical version labels, CI claims and feature limitations reflect the original snapshot, not fresh validation.

**Lumino 2.4.56 development snapshot** · Native C++17 runtime · LuminoVM (LVM) · Lumino Value System (LVS) · `.lmno` programs

> Write. Run. Create.  
> This page documents the `native-2.4.56-lvm` branch. **2.4.56 is the runtime and VS Code extension version**; the engine's historical documentation/version strings may use different development labels. This branch is a preview, not a stability promise.

Lumino is an experimental programming language with typed variables, arbitrary-precision integers, explicit module imports, first-class functions and classes, and a native bytecode VM. It runs **without a Python interpreter**. Lumino focuses on explicit language constructs, native extensibility and observable execution.

## Try Lumino

~~~lmno
addm //lumlan//
lumlan.init()
var name:(string)="Lumino"
lumlan.cprint("Hello, \f{name}!\n")
~~~

Save as `hello.lmno` and run `lumino hello.lmno` (or `.\dist\lumino.exe hello.lmno` in Windows PowerShell when using the local build).

**[Official online Playground](https://luminolanguage.github.io/playground/)** — hosts newer runtime versions; this historical snapshot may not be selectable. The [repository editor](playground/) is a separate static editor. Browser execution has virtual files and restricted system capabilities.

## What makes this branch interesting?

| Feature | Actual state |
| --- | --- |
| **LuminoVM (LVM)** | The runtime uses compiled bytecode rather than interpreting AST nodes. Generic stack bytecode and specialized typed/register loops coexist. |
| **Lumino Value System (LVS)** | Type-specific values and small-integer fast paths; arbitrary-precision promotion on overflow. |
| **Resource observability (rescon)** | Monitor memory, CPU/time, module states and LVM counters. **No enforced memory/time limits yet.** |
| **Packages (LPM 0.2 preview)** | Source packages and platform-specific native packages; DLL/SO binaries require a matching private ABI. |
| **Built-in modules** | `lumlan`, `math`, `random`, `time`, `filemgr`, `OS`, `smanip` and `rescon`. |
| **lumWebsite** | Optional native module installed separately through LPM; local development HTTP and static HTML export. |
| **VS Code 2.4.56** | Syntax highlighting, run/check commands and running an individual saved `.lmno` file without a folder. |

The VM is **not a JIT** and does not produce persistent bytecode files; performance depends on workload. Native modules run with the user's privileges and are not sandboxed.

## Quick start

### Windows (MSYS2 UCRT64)

Install toolchain packages in the **MSYS2 UCRT64** shell:

~~~bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-binutils mingw-w64-ucrt-x86_64-boost mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja
~~~

In PowerShell, from the repository root:

~~~powershell
.\compile.bat
.\dist\lumino.exe --version
.\dist\lumino.exe examples\test.lmno
.\dist\lumino.exe --benchmark
~~~

Keep compatible runtime DLLs alongside the Windows executable when your build supplies them. `lumWebsite` requires a matching external package; it is **not** preinstalled.

### Linux

With CMake, a C++17 compiler and the project dependencies:

~~~bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix dist
~~~

Linux builds that include LPM need the documented development dependencies for libcurl/OpenSSL. See [native build notes](NATIVE.md).

### VS Code

The extension source is under [`vscode-extension/`](vscode-extension/). On trusted workspaces, run with **Ctrl+F5**, check with **Ctrl+Shift+F5**. Version 2.4.56 also supports directly opening a saved `.lmno` file without a workspace folder. This branch's extension is not proof of a Marketplace publication or a new downloadable Windows binary.

## Documentation

- **[Programming guide (French, 2.4.51)](Guide-Lumino.md)** — learn syntax step by step.
- **[Language reference](LANGUAGE.md)** — expressions, data, functions and modules.
- **[Playground](playground/)** and [playground instructions](playground/README.md).
- **[VM & values](LVS.md)** · **[Resource control](docs/packages/RESCON.md)** · **[Package manager](LPM.md)**.
- [File manager](docs/packages/FILEMGR.md) · [OS](docs/packages/OS.md) · [String manipulation](docs/packages/SMANIP.md).
- [lumWebsite](docs/packages/WEBSITE.md) · [HTTP client](docs/packages/API.md) · [Native SDK](NATIVE-SDK.md).
- [Version history](CHANGELOG.md) · [Native compatibility](NATIVE.md).

## Modules and packages

~~~lmno
addm //math// as //m//
var root:(float)=from #m# use {function("sqrt",(25,))}
m.init()
~~~

`addm` registers a module; `.init()` initializes its public members. Selective `from ... use` access is also supported. Named function calls use **tuple** arguments: `(25,)` is a one-element tuple, whereas `(25)` is just a grouped expression.

LPM is intended to be available as the separate `lpm` executable:

~~~text
lpm --version
lpm search
lpm install PACKAGE_NAME
lpm list
lpm verify
~~~

The registry and installation must actually be configured; package availability is not guaranteed. The 2.4 layout separates bundled metadata (`packages/int`) from installed external packages (`packages/ext`). Native packages must match the engine ABI and platform.

## Development status and safety

- Resource limits, garbage collection, OS-level DLL unloading and sandboxing are **not implemented** by `rescon`.
- `LUMINO_VM=0` disables typed specialization but **still uses generic LVM bytecode**, not AST interpretation.
- `lumWebsite` development HTTP server is loopback-only, not production hosting; exported HTML is static.
- The private native C++ ABI is **v5** in this branch; rebuild native extensions after incompatible changes.
- General named arguments for arbitrary user functions, production web sessions, broad Unicode parity and stable binary portability are not promised.
- Check **GitHub Actions** and run the test suites for real build status. Documentation updates alone do not validate runtime behavior.

**Repository:** [JJCookieLabs-Group/LuminoLanguage](https://github.com/JJCookieLabs-Group/LuminoLanguage) · [This branch](https://github.com/JJCookieLabs-Group/LuminoLanguage/tree/native-2.4.56-lvm)

### 2.4.56
New `string.smanip.encode(encoding)` method: Base64/Base64url, Hex, UTF-8/16/32, ASCII and Latin-1. See [SMANIP.md](docs/packages/SMANIP.md).

**Syntax convenience (2.4.56):** `function("f",(x))` now accepts a single argument without a trailing comma. The original `(x,)` spelling remains valid; ordinary tuples are unchanged.

---

**Tags:** `lumino` · `programming-language` · `historical` · `package-manager` · `cpp17` · `native-runtime` · `bytecode-vm`
