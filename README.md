# Lumino 2.5.3

![Language](https://img.shields.io/badge/runtime-C%2B%2B23-2468a2)
![Branch](https://img.shields.io/badge/status-historical-64748b)
![Files](https://img.shields.io/badge/files-.lmno-orange)

**A native programming language with typed declarations, modules and a bytecode virtual machine.**

This branch preserves the Lumino 2.5.3 development history. Historical native branch; not the current stable release. The source metadata version is `2.5.0`; the branch name is `2.5.3`. The original README retains the 2.5.0 introduction; metadata and branch name should not be confused.

[Official website](https://luminolanguage.github.io/) · [Package registry](https://github.com/LuminoLanguage/LuminoPackageRegistry) · [Current Playground](https://luminolanguage.github.io/playground/)

## Downloads

| Download | Description |
| --- | --- |
| [Archived source ZIP](https://github.com/JJCookieLabs-Group/LuminoLanguage/archive/70ee5130b9f4c340db25ec83dfcc11511586a00b.zip) | Exact source revision before this documentation reorganization. |
| [Current branch source](https://github.com/JJCookieLabs-Group/LuminoLanguage/tree/native-2.5.3) | Source and maintained links for this branch. |
| [Current official downloads](https://luminolanguage.github.io/) | Newer stable runtime, installer and editor tooling; not this historical build. |

Binary availability for this historical snapshot depends on its original build artifacts. No new binaries are published by this documentation change.

## Hello, Lumino

~~~lmno
addm //lumlan//
lumlan.init()
lumlan.cprint("Hello, Lumino!")
~~~

Save as `hello.lmno` and run `lumino hello.lmno` using a compatible runtime.

## Explore the source

- [Language reference](LANGUAGE.md) and [programming guide (French)](Guide-Lumino.md)
- [Native build notes](NATIVE.md) and [native SDK](NATIVE-SDK.md)
- [Virtual machine and values](LVS.md)
- [Package manager](LPM.md)
- [Package documentation](docs/packages/)
- [Examples](examples/) and [VS Code extension](vscode-extension/)
- [Changelog](CHANGELOG.md)

## Package documentation

- [HTTP client](docs/packages/API.md)
- [File manager](docs/packages/FILEMGR.md)
- [Operating system](docs/packages/OS.md)
- [String manipulation](docs/packages/SMANIP.md)
- [Resource monitoring](docs/packages/RESCON.md)
- [lumWebsite](docs/packages/WEBSITE.md)
- [LGUI](docs/packages/LGUI.md)

## Build and compatibility

This branch uses a native C++23 toolchain and its own module ABI. Historical packages and runtime versions are not automatically interchangeable. Native extensions execute with the user's privileges; browser tools have a separate restricted environment.

For branch-specific build commands, performance notes, runtime details and limitations, consult the [Original branch README at the archived revision](https://github.com/JJCookieLabs-Group/LuminoLanguage/blob/70ee5130b9f4c340db25ec83dfcc11511586a00b/README.md). The archived revision remains unchanged.

## Tags

`lumino` · `programming-language` · `c-plus-plus` · `virtual-machine` · `package-manager` · `historical`
