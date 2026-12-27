<p align="center"><img src="vscode-extension/images/logo.png" alt="Lumino logo" width="100"></p>

# Lumino Programming Language — 2.6.2 Stable

<p align="center"><img alt="Stable release" src="https://img.shields.io/badge/Stable-2.6.2-228B22"> <img alt="C++23" src="https://img.shields.io/badge/runtime-C%2B%2B23-2457A7"> <img alt="Native VM" src="https://img.shields.io/badge/VM-LVM-64748B"></p>

**Native system programming and Typed VM.** Lumino 2.6.2 Stable adds the integrated systcm System Command Module (64 public names), including controlled process execution, bounds-checked native buffers, integer/float memory operations, file locks, atomic writes and OS-backed randomness. It also includes Typed VM optimizations and compact byte buffers. Windows, Linux, LPM and VSIX validation passed on the engine commit [`7acafe7`](https://github.com/JJCookieLabs-Group/LuminoLanguage/commit/7acafe739ed8aed7c7ded4bdec617d6d4e97d5d1).

**[Official Lumino website](https://luminolanguage.github.io/)** · [Documentation](https://luminolanguage.github.io/docs/) · [Online playground](https://luminolanguage.github.io/playground/) · [Downloads](https://luminolanguage.github.io/download/)

## Downloads

- [Stable release and SHA-256 checksums](https://github.com/JJCookieLabs-Group/LuminoLanguage/releases/tag/v2.6.2) (published after installer validation).
- [Windows x64 runtime + LPM](https://github.com/JJCookieLabs-Group/LuminoLanguage/releases/download/v2.6.2/lumino-runtime-windows-x64.zip) · [PowerShell installer](https://github.com/JJCookieLabs-Group/LuminoLanguage/releases/download/v2.6.2/install-runtime.ps1).
- [Linux x64 runtime + SDK](https://github.com/JJCookieLabs-Group/LuminoLanguage/releases/download/v2.6.2/lumino-runtime-linux-x64.zip) — the tested CI binary requires glibc 2.43; build from source on older distributions.
- [VS Code extension 2.6.2](https://github.com/JJCookieLabs-Group/LuminoLanguage/releases/download/v2.6.2/lumino-2.6.2.vsix) (runtime installed separately).
- [Validated engine source ZIP](https://github.com/JJCookieLabs-Group/LuminoLanguage/archive/7acafe739ed8aed7c7ded4bdec617d6d4e97d5d1.zip) · [Original CI artifacts](https://github.com/JJCookieLabs-Group/LuminoLanguage/actions/runs/52003351362) (temporary, may require sign-in).

Previous stable version: [2.6.0 source](https://github.com/JJCookieLabs-Group/LuminoLanguage/tree/history/2.6.0) · [2.6.0 distribution](https://github.com/JJCookieLabs-Group/LuminoLanguage/tree/history/distribution-2.6.0). Development continues on [native-2.6.3](https://github.com/JJCookieLabs-Group/LuminoLanguage/tree/native-2.6.3).

## Start exploring

~~~lmno
from #Console# use {println("Hello, Lumino!")}
~~~

Save as `hello.lmno` and run `lumino hello.lmno` with the 2.6.2 runtime.

~~~lmno
addm //systcm,Console//
#[systcm,Console]#.init()
var p:(int)=systcm.malloc(8)
systcm.store32(p,42)
Console.println(systcm.load32(p))
systcm.free(p)
~~~

## Documentation

- [Module and package documentation](docs/packages/)
- [Language reference](LANGUAGE.md)
- [Build and usage instructions](docs/USAGE.md) · [Historical branch notes](docs/BRANCH-NOTES.md)
- [Changelog](CHANGELOG.md)
- [French guide](Guide-Lumino-2.6.0.md)
- [Package manager](LPM.md)
- [Native SDK](NATIVE-SDK.md)
- [systcm API](docs/packages/SYSTCM.md) · [Typed VM experiment](TYPED-261-EXPERIMENT.md)

## Compatibility

Native modules require a matching platform, compiler and runtime ABI. Browser support is separate; desktop-native functions are not available in WebAssembly. Performance results apply to the particular measured workload and configuration. See the [current project overview](https://github.com/JJCookieLabs-Group/LuminoLanguage/tree/main) and [package registry](https://github.com/LuminoLanguage/LuminoPackageRegistry).

---

**Tags:** programming-language · cpp23 · native-runtime · bytecode · lumino · stable · native-2.6.2
