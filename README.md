# LPM 0.3.1 | Independent package manager

> Independent LPM distribution for existing Lumino 2.6.x installations. The Lumino engine source is unchanged.

[Install/update LPM only](docs/LPM-STANDALONE.md) · [LPR package registry](https://github.com/LuminoLanguage/LuminoPackageRegistry)

**Tags:** lumino, lpm, package-manager, windows, standalone, version-routing

---

<p align="center"><img src="vscode-extension/images/logo.png" alt="Lumino logo" width="100"></p>

# Lumino — 2.6.2

<p align="center"><img alt="Experimental branch" src="https://img.shields.io/badge/Experimental%20branch-2.6.2-B7791F"> <img alt="C++23" src="https://img.shields.io/badge/runtime-C%2B%2B23-2457A7"> <img alt="Native VM" src="https://img.shields.io/badge/VM-LVM-64748B"></p>

**Native system programming and Typed VM.** The experimental 2.6.2 candidate adds the integrated systcm System Command Module (64 public names), including controlled process execution, bounds-checked native buffers, integer/float memory operations, file locks, atomic writes and OS-backed randomness. It also includes the Typed VM optimization. The Windows, Linux, LPM and VSIX CI for this snapshot passed; it is separate from the stable downloads.

## Downloads

- [Source ZIP for this exact original snapshot](https://github.com/JJCookieLabs-Group/LuminoLanguage/archive/c84356e73b39e6b38870377623c6656060bf934f.zip) — reproducible pre-documentation source.
- [Tested 2.6.2 Windows runtime](https://github.com/JJCookieLabs-Group/LuminoLanguage/actions/runs/51995706105/artifacts/17930867646) · [Linux runtime](https://github.com/JJCookieLabs-Group/LuminoLanguage/actions/runs/51995706105/artifacts/17931145853) · [VSIX](https://github.com/JJCookieLabs-Group/LuminoLanguage/actions/runs/51995706105/artifacts/17930991158). GitHub CI artifacts are temporary and may require sign-in.

For the separately distributed stable 2.6.0, use the [Windows ZIP](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/downloads/lumino-runtime-windows-x64.zip), [installer](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/install-runtime.ps1) or [VSIX](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/downloads/lumino-2.6.0.vsix). These are not binaries of this experimental branch.

## Start exploring

~~~lmno
from #Console# use {println("Hello, Lumino!")}
~~~

Save as hello.lmno and use a runtime built for this branch: lumino hello.lmno.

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
- [Original branch notes / build instructions](docs/BRANCH-NOTES.md)
- [Changelog](CHANGELOG.md)
- [French guide](Guide-Lumino-2.6.0.md)
- [Package manager](LPM.md)
- [Native SDK](NATIVE-SDK.md)
- [systcm API](docs/packages/SYSTCM.md) · [Typed VM experiment](TYPED-261-EXPERIMENT.md)

## Compatibility

Native modules require a matching platform, compiler and runtime ABI. Browser support is separate; desktop-native functions are not available in WebAssembly. Performance results apply to the particular measured workload and configuration. See the [current project overview](https://github.com/JJCookieLabs-Group/LuminoLanguage/tree/main) and [package registry](https://github.com/LuminoLanguage/LuminoPackageRegistry).

---

**Tags:** programming-language · cpp23 · native-runtime · bytecode · lumino · native-2.6.2
