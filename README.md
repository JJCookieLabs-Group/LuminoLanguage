<p align="center"><img src="vscode-extension/images/logo.png" alt="Lumino logo" width="100"></p>

# Lumino — 2.6.1 candidate

<p align="center"><img alt="Experimental branch" src="https://img.shields.io/badge/Experimental%20branch-2.6.1%20candidate-B7791F"> <img alt="C++23" src="https://img.shields.io/badge/runtime-C%2B%2B23-2457A7"> <img alt="Native VM" src="https://img.shields.io/badge/VM-LVM-64748B"></p>

**Generic VM optimization.** Experimental Generic and Optimized VM performance work. The validated engine snapshot retains 2.6.0 version metadata; the branch is a candidate for 2.6.1, not an officially published 2.6.1 release. See the phase reports for workload-specific measurements and limits.

## Downloads

- [Source ZIP for this exact original snapshot](https://github.com/JJCookieLabs-Group/LuminoLanguage/archive/fd1fedcfd499338429b84b44ad971961b9636f2c.zip) — reproducible pre-documentation source.
- [Candidate Windows/Linux comparison run](https://github.com/JJCookieLabs-Group/LuminoLanguage/actions/runs/51921023576) · [Native Windows and VSIX run](https://github.com/JJCookieLabs-Group/LuminoLanguage/actions/runs/51921023579). These are candidate builds, not a published 2.6.1 release; artifacts may expire.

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
- [French guide](Guide-Lumino-2.6.0.md)
- [Package manager](LPM.md)
- [Native SDK](NATIVE-SDK.md)
- [Final optimization report](GENERIC-261-PHASE7.md) · [Release validation](RELEASE-261-VALIDATION.md)

## Compatibility

Native modules require a matching platform, compiler and runtime ABI. Browser support is separate; desktop-native functions are not available in WebAssembly. Performance results apply to the particular measured workload and configuration. See the [current project overview](https://github.com/JJCookieLabs-Group/LuminoLanguage/tree/main) and [package registry](https://github.com/LuminoLanguage/LuminoPackageRegistry).

---

**Tags:** programming-language · cpp23 · native-runtime · bytecode · lumino · perf-generic-2.6
