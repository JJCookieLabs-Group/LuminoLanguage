<p align="center"><img src="vscode-extension/images/logo.png" alt="Lumino logo" width="100"></p>

# Lumino Programming Language — 2.6.3

![Runtime](https://img.shields.io/badge/runtime-C%2B%2B23-2457A7) ![VM](https://img.shields.io/badge/VM-LumVM-64748B)

Lumino is a lightweight, general-purpose programming language with a native runtime, optimized virtual machine (LumVM), and integrated package manager (LPM).

**[Official website](https://luminolanguage.github.io/) · [Documentation](https://luminolanguage.github.io/docs/) · [Downloads](https://github.com/JJCookieLabs-Group/LuminoLanguage/releases)**

## What's new in 2.6.3

- Compile source to portable LMC2 bytecode with `lumino --compile file.lmno`; LMC1 remains readable.
- `codeExtension` offers command-line arguments and runtime context; `pkgExtension` remains compatible.
- Native packed integer operations avoid allocating individual boxed values for find, count, reverse, clear, pop and indexed deletion.
- Stable distribution is published only after CI passes. The previous [2.6.2 release](https://github.com/JJCookieLabs-Group/LuminoLanguage/releases/tag/v2.6.2) is preserved.

## Quick start

```lmno
from #Console# use {println("Hello, Lumino!")}
```

`lumino hello.lmno` runs source; `lumino --compile hello.lmno` creates verified LMC2 bytecode.

[Language reference](LANGUAGE.md) · [LMC and codeExtension](LMC.md) · [Packages](https://github.com/LuminoLanguage/LuminoPackageRegistry) · [Build guide](docs/USAGE.md) · [Performance tests](docs/PERFORMANCE_263.md) · [Changelog](CHANGELOG.md)

Native packages require a matching platform and ABI. LMC is bytecode, not an OS executable or sandbox. The browser runtime is validated separately.

**Tags:** programming-language · native-runtime · bytecode · virtual-machine · lumino
