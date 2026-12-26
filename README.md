<p align="center"><img src="vscode-extension/images/logo.png" alt="Lumino logo" width="100"></p>

# Lumino — 2.6.0

<p align="center"><img alt="Stable distribution" src="https://img.shields.io/badge/Stable%20distribution-2.6.0-228B22"> <img alt="C++23" src="https://img.shields.io/badge/runtime-C%2B%2B23-2457A7"> <img alt="Native VM" src="https://img.shields.io/badge/VM-LVM-64748B"></p>

**Stable Windows runtime and VS Code distribution.** The verified Windows x64 runtime archive (Lumino + LPM), checksum, runtime installer and thin VS Code extension are maintained on this distribution branch. The VSIX contains highlighting, completion, Run and debugger support, not a bundled runtime.

## Downloads

- [Source ZIP for this exact original snapshot](https://github.com/JJCookieLabs-Group/LuminoLanguage/archive/316d7f688ef465c206bad6e2eabdffdaeddb8422.zip) — reproducible pre-documentation source.
- [Windows x64 runtime + LPM](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/downloads/lumino-runtime-windows-x64.zip) · [SHA-256](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/downloads/lumino-runtime-windows-x64.zip.sha256).
- [VS Code extension](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/downloads/lumino-2.6.0.vsix) · [SHA-256](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/downloads/lumino-2.6.0.vsix.sha256).
- [Runtime-only PowerShell installer](https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/install-runtime.ps1).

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
- [French guide](Guide-Lumino-2.6.0.md)
- [Package manager](LPM.md)
- [Native SDK](NATIVE-SDK.md)

## Compatibility

Native modules require a matching platform, compiler and runtime ABI. Browser support is separate; desktop-native functions are not available in WebAssembly. Performance results apply to the particular measured workload and configuration. See the [current project overview](https://github.com/JJCookieLabs-Group/LuminoLanguage/tree/main) and [package registry](https://github.com/LuminoLanguage/LuminoPackageRegistry).

---

**Tags:** programming-language · cpp23 · native-runtime · bytecode · lumino · vsix
