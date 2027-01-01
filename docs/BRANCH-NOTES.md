# Historical branch notes

This preserves the README from the original source snapshot. Some version labels or download information may be historical. [Current branch overview](../README.md).

# Lumino — Native programming language

> **Lumino 2.6.0 Stable** · Native C++23 runtime · LumVM, CLVS, LAVS and LVCS. The [2.5.0 stable branch](https://github.com/JJCookieLabs-Group/LuminoLanguage/tree/native-2.5.0) is preserved. Native modules require the matching SDK; old 2.5 source can temporarily use `LUMINO_LEGACY=1` during migration.

Lumino is a typed programming language with arbitrary-precision integers, explicit imports, first-class functions and classes, an optimized bytecode VM and the version-aware LPM 0.3 package manager. It runs without a Python interpreter.

## Try Lumino 2.6.0

~~~lmno
from #Console# use {println("Hello, Lumino!")}
~~~

Save as `hello.lmno` and run `lumino hello.lmno`.

For Windows x64, use the [runtime-only installer](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/install-runtime.ps1) (Lumino and LPM) or the [runtime ZIP](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/downloads/lumino-runtime-windows-x64.zip). The Windows binary archive is published after its own successful CI. The lightweight [VSIX](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/downloads/lumino-2.6.0.vsix) uses the installed engine and provides syntax highlighting, completion, run and debugging.

**[Run Lumino online](https://luminolanguage.github.io/playground/)** — select **2.6.0 · C++ / WASM**. Browser execution has virtual files and no desktop native modules, worker threads, shell, or host metrics.

~~~lmno
from //math// load {sqrt}
function main(;return:(VOID)):{
    from #Console# use {println(sqrt(81))}
}
main()
~~~

See [2.6 syntax](../SYNTAX_260.md), [Console](packages/CONSOLE.md), [multitasks](packages/MULTITASKS.md), [debugging](../DEBUGGER.md), [LumVM and values](../LVS.md), and [LPM](../LPM.md) and [version-aware package routing](../LPR_ROUTING.md). The optimized LumVM uses guarded native/register operations with generic fallback, not JIT or persistent bytecode. Benchmark with `lumino tests/benchmarks/duel260.lmno`; run repeated comparisons on the same machine.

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
.\dist\lumino.exe hello.lmno
.\dist\lumino.exe --benchmark
~~~

Keep compatible runtime DLLs alongside the Windows executable when your build supplies them. `lumWebsite` requires a matching external package; it is **not** preinstalled.

### Linux

With CMake, a C++23 compiler and the project dependencies:

~~~bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix dist
~~~

Linux builds that include LPM need the documented development dependencies for libcurl/OpenSSL. See [native build notes](../NATIVE.md).

### Running installed modules

Run a module without creating a separate script:

~~~bash
lumino --mdl MODULE [ARGS...]
~~~

`--module` is an alias. For example, an installed package named `jjc1` may provide `lumino --mdl jjc1 --gui` or `lumino --mdl jjc1 create ...`. Arguments are passed unchanged as a list of strings (excluding the executable, option and module name). The command uses normal module resolution; it does not install a missing package automatically.

A source module must expose a public `pkgExtension` method named `main` accepting that list:

~~~lmno
addm //pkgExtension, Console//
#[pkgExtension, Console]#.init()
pkgExtension.defin("main",(args:(lst)),return:(int)):{
    for (arg:(string) in args):{Console.println(arg)}
    return 0
}
~~~

Native modules may export a callable named `main` with the same argument contract. Return an integer between 0 and 255 as the process exit status, or `VOID` for success (0). Unknown modules, missing entry points and invalid return values fail with a diagnostic and nonzero exit status.

### VS Code

The extension source is under [`vscode-extension/`](../vscode-extension/). On trusted workspaces, open a saved `.lmno` file and use **▶ Run Lumino File** or F5 to debug. Install the [2.6.0 VSIX](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/downloads/lumino-2.6.0.vsix) through Extensions: Install from VSIX. The extension does not bundle the runtime. Marketplace publication is separate.

## Documentation

- **[Programming guide (French, 2.6.0)](../Guide-Lumino-2.6.0.md)** — 21 chapters with tested examples, from Hello World to packages and multitasking.
- [Archived programming guide (French, 2.5.0)](../Guide-Lumino.md) — for legacy programs.
- **[Language reference](../LANGUAGE.md)** — expressions, data, functions and modules.
- **[Playground](../playground/)** and [playground instructions](../playground/README.md).
- **[VM & values](../LVS.md)** · **[Resource control](packages/RESCON.md)** · **[Package manager](../LPM.md)**.
- [File manager](packages/FILEMGR.md) · [OS](packages/OS.md) · [String manipulation](packages/SMANIP.md).
- [lumWebsite](packages/WEBSITE.md) · [HTTP client](packages/API.md) · [Native SDK](../NATIVE-SDK.md).
- [Version history](../CHANGELOG.md) · [Native compatibility](../NATIVE.md).

## Historical module syntax (2.5 migration only)

The examples below are historical and require `LUMINO_LEGACY=1`. For 2.6 programs use Console, ordinary functions and the direct imports shown above.

~~~lmno
addm //lumlan, math, random// as //math: m//
#[lumlan, m, random]#.init()
lumlan.cprint(m.sqrt(81))
~~~

Grouped imports and initialization are sequential. Existing single-module syntax remains valid.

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

## Compatibility and limitations (2.6.0)

- `rescon` measures resources and exposes garbage collection; per-worker timeout and estimated managed-heap limits are available through `multitasks`. Neither is a security sandbox or an OS-level DLL unloader.
- `LUMINO_VM=0` disables typed specialization but **still uses generic LumVM bytecode**, not AST interpretation.
- `lumWebsite` development HTTP server is loopback-only, not production hosting; exported HTML is static.
- The private native C++ ABI uses revision 9, `lumino-private-9-clvs-extended-cow-cxx23`. Matching SDK, platform and compiler dependencies remain required; rebuild older native extensions.
- General named arguments for arbitrary user functions, production web sessions, broad Unicode parity and stable binary portability are not promised.
- Check **GitHub Actions** and run the test suites for real build status. Documentation updates alone do not validate runtime behavior.

**Repository:** [JJCookieLabs-Group/LuminoLanguage](https://github.com/JJCookieLabs-Group/LuminoLanguage) · [Version archive (2.4.56)](https://github.com/JJCookieLabs-Group/LuminoLanguage/tree/history/2.4.56)

### Historical syntax changes in 2.4.56
New `string.smanip.encode(encoding)` method: Base64/Base64url, Hex, UTF-8/16/32, ASCII and Latin-1. See [packages/SMANIP.md](packages/SMANIP.md).

**Syntax convenience (2.4.56):** `function("f",(x))` now accepts a single argument without a trailing comma. The original `(x,)` spelling remains valid; ordinary tuples are unchanged.
