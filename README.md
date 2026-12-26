<p align="center">
  <img src="vscode-extension/images/logo.png" alt="Lumino logo" width="104">
</p>

<h1 align="center">Lumino</h1>
<p align="center"><strong>A native, typed scripting language with its own virtual machine.</strong></p>

<p align="center">
  <a href="https://github.com/JJCookieLabs-Group/LuminoLanguage/tree/main"><img alt="Stable 2.6.0" src="https://img.shields.io/badge/stable-2.6.0-228B22"></a>
  <img alt="C++23 runtime" src="https://img.shields.io/badge/runtime-C%2B%2B23-2457A7">
  <a href="https://github.com/LuminoLanguage/LuminoPackageRegistry"><img alt="LPM 0.3.0" src="https://img.shields.io/badge/LPM-0.3.0-64748B"></a>
  <a href="https://luminolanguage.github.io/playground/"><img alt="WebAssembly playground" src="https://img.shields.io/badge/try-WebAssembly-654FF0"></a>
</p>

<p align="center">
  <a href="https://luminolanguage.github.io/">Website</a> ·
  <a href="https://luminolanguage.github.io/playground/">Try online</a> ·
  <a href="#downloads">Downloads</a> ·
  <a href="Guide-Lumino-2.6.0.md">French guide</a>
</p>

Lumino is a programming language for scripts, learning and building small applications. Its native C++23 implementation runs bytecode in the Lumino Virtual Machine (LVM), without a Python interpreter. Modules and external packages are explicit, and the language includes typed variables, arbitrary-precision integers, functions, collections and classes.

## Get started

Save a file named `hello.lmno`:

~~~lmno
from #Console# use {println("Hello, Lumino!")}
~~~

Run it:

~~~text
lumino hello.lmno
~~~

Or try it immediately in the [browser playground](https://luminolanguage.github.io/playground/). For example:

~~~lmno
function square(n:(int);return:(int)):{
    return n*n
}
from #Console# use {println(square(12))}
~~~

## Downloads

### Stable — 2.6.0

| Download | Description |
|---|---|
| [Windows x64 runtime ZIP](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/downloads/lumino-runtime-windows-x64.zip) · [SHA-256](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/downloads/lumino-runtime-windows-x64.zip.sha256) | Lumino + LPM and required runtime DLLs |
| [Windows runtime installer](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/install-runtime.ps1) | Install or update Lumino + LPM |
| [VS Code extension (VSIX)](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/downloads/lumino-2.6.0.vsix) · [SHA-256](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/downloads/lumino-2.6.0.vsix.sha256) | Highlighting, basic completion, Run and debugger; requires the installed runtime |
| [Source ZIP](https://github.com/JJCookieLabs-Group/LuminoLanguage/archive/refs/heads/main.zip) | Build on Windows or Linux using the [build instructions](docs/USAGE.md) |
| [Playground](https://luminolanguage.github.io/playground/) | Run Lumino in your browser using WebAssembly |

The Windows runtime ZIP is published separately on the `vsix` branch after its build is tested. Installing only the extension does not install Lumino.

### Experimental — 2.6.2

[See the experimental branch](https://github.com/JJCookieLabs-Group/LuminoLanguage/tree/native-2.6.2), which includes the updated Typed VM and the native `systcm` module. This is separate from the stable version.

Tested CI artifacts (GitHub sign-in may be required; artifacts are temporary):
[Windows runtime](https://github.com/JJCookieLabs-Group/LuminoLanguage/actions/runs/51995706105/artifacts/17930867646) ·
[Linux runtime](https://github.com/JJCookieLabs-Group/LuminoLanguage/actions/runs/51995706105/artifacts/17931145853) ·
[VSIX](https://github.com/JJCookieLabs-Group/LuminoLanguage/actions/runs/51995706105/artifacts/17930991158).

## What Lumino offers

- **Types and collections:** integers, floats, strings, lists, dictionaries, sets and tuples.
- **A virtual machine:** generic bytecode with guarded optimizations for supported operations and functions.
- **Modules and packages:** built-in Console, math, file management, OS facilities, string manipulation and native multitasking; LPM installs external modules.
- **Developer tools:** debugger, lightweight VS Code extension and browser playground.
- **Extensibility:** native modules require the matching private ABI, platform and toolchain.

## Packages

~~~text
lpm search
lpm install PACKAGE_NAME
lpm list
lpm verify
~~~

Explore the [Lumino Package Registry](https://github.com/LuminoLanguage/LuminoPackageRegistry). Package availability and compatibility depend on the target runtime and platform.

## Documentation

| Learn | Reference |
|---|---|
| [Programming guide (French, 2.6.0)](Guide-Lumino-2.6.0.md) | [Syntax 2.6](SYNTAX_260.md) |
| [Built-in and external module documentation](docs/packages/) | [Language reference](LANGUAGE.md) |
| [Build, run and migration](docs/USAGE.md) | [LVM and values](LVS.md) |
| [Package manager](LPM.md) | [Version routing](LPR_ROUTING.md) |
| [Debugger](DEBUGGER.md) | [Native SDK and compatibility](NATIVE-SDK.md) |
| [Release history](CHANGELOG.md) | [Native build notes](NATIVE.md) |

## Scope and compatibility

Lumino is under active development. Native modules and ABI compatibility vary by version. The browser does not support desktop native modules, worker threads or host shell access. `lumWebsite` is an external development server package, not production hosting. Historical 2.5 programs may require migration or the explicit legacy mode.

For performance comparisons, use the same workload, inputs, runtime settings and machine. See the [CI history](https://github.com/JJCookieLabs-Group/LuminoLanguage/actions) for tested build status.

---

**Tags:** `programming-language` · `scripting` · `cpp23` · `virtual-machine` · `bytecode` · `webassembly` · `package-manager` · `vscode` · `windows` · `linux`
