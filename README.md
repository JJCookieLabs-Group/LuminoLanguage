<p align="center"><img src="vscode-extension/images/logo.png" alt="Lumino logo" width="100"></p>

# Lumino — 2.6.0-alpha2

<p align="center"><img alt="Experimental branch" src="https://img.shields.io/badge/Experimental%20branch-2.6.0--alpha2-B7791F"> <img alt="C++23" src="https://img.shields.io/badge/runtime-C%2B%2B23-2457A7"> <img alt="Native VM" src="https://img.shields.io/badge/VM-LVM-64748B"></p>

**Language syntax and module experiment.** Develops native function and class declarations, module namespaces, selective imports, explicit super dispatch and function-reference callbacks. Historical experimental branch; verify syntax and ABI before using packages.

## Downloads

- [Source ZIP for this exact original snapshot](https://github.com/JJCookieLabs-Group/LuminoLanguage/archive/851f69e48d06965345b97d53694d12c80a4fd62a.zip) — reproducible pre-documentation source.
- [Builds for this branch](https://github.com/JJCookieLabs-Group/LuminoLanguage/actions?query=branch%3Anative-2.6.0-alpha2) — inspect the available CI runs; older artifacts may have expired.

For the separately distributed stable 2.6.0, use the [Windows ZIP](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/downloads/lumino-runtime-windows-x64.zip), [installer](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/install-runtime.ps1) or [VSIX](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/downloads/lumino-2.6.0.vsix). These are not binaries of this experimental branch.

## Start exploring

Open the branch-specific [language reference](LANGUAGE.md) for its syntax and sample programs. The native runtime is built with its matching C++ toolchain; do not assume syntax added in later versions is available here.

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

**Tags:** programming-language · cpp23 · native-runtime · bytecode · lumino · native-2.6.0-alpha2
