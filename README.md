<p align="center"><img src="vscode-extension/images/logo.png" alt="Lumino logo" width="100"></p>

# Lumino — 2.6.0 COW

<p align="center"><img alt="Experimental branch" src="https://img.shields.io/badge/Experimental%20branch-2.6.0%20COW-B7791F"> <img alt="C++23" src="https://img.shields.io/badge/runtime-C%2B%2B23-2457A7"> <img alt="Native VM" src="https://img.shields.io/badge/VM-LVM-64748B"></p>

**Runtime memory and task experiment.** Experiments with copy-on-write worker snapshots, resource controls, native task reuse, debugging and runtime optimization. Measurements are workload-specific; see the branch changelog and test folders.

## Downloads

- [Source ZIP for this exact original snapshot](https://github.com/JJCookieLabs-Group/LuminoLanguage/archive/928ace4a9671d590e8a565921230c02194aae1ea.zip) — reproducible pre-documentation source.
- [Builds for this branch](https://github.com/JJCookieLabs-Group/LuminoLanguage/actions?query=branch%3Anative-2.6.0-alpha2-cow) — inspect the available CI runs; older artifacts may have expired.

For the separately distributed stable 2.6.0, use the [Windows ZIP](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/downloads/lumino-runtime-windows-x64.zip), [installer](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/install-runtime.ps1) or [VSIX](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/downloads/lumino-2.6.0.vsix). These are not binaries of this experimental branch.

## Start exploring

~~~lmno
from #Console# use {println("Hello, Lumino!")}
~~~

Save as hello.lmno and use a runtime built for this branch: lumino hello.lmno.

## Documentation

- [Module and package documentation](docs/packages/)
- [Language reference](LANGUAGE.md)
- [Original branch notes / build instructions](docs/BRANCH-NOTES.md)
- [Changelog](CHANGELOG.md)
- [French guide](Guide-Lumino-2.4.51.md)
- [Package manager](LPM.md)
- [Native SDK](NATIVE-SDK.md)

## Compatibility

Native modules require a matching platform, compiler and runtime ABI. Browser support is separate; desktop-native functions are not available in WebAssembly. Performance results apply to the particular measured workload and configuration. See the [current project overview](https://github.com/JJCookieLabs-Group/LuminoLanguage/tree/main) and [package registry](https://github.com/LuminoLanguage/LuminoPackageRegistry).

---

**Tags:** programming-language · cpp23 · native-runtime · bytecode · lumino · native-2.6.0-alpha2-cow
