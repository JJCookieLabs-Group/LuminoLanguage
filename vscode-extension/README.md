# Lumino Language 2.6.0-alpha2

Lumino 2.6.0-alpha2 is an experimental native LVM runtime with Console, ordinary functions and isolated multitasks, with **LPM 0.2.0-dev1**. Windows x64 VSIX bundles the matching tested Lumino and LPM executables and GCC runtime DLLs. lumWebsite is an optional separate native package. No Python required for execution. Linux hosts need compatible `lumino` and `lpm` via PATH or settings. See [Language reference](docs/LANGUAGE.md) and [Native SDK](docs/NATIVE-SDK.md). Marketplace publication is separate. This local VSIX has extension version 2.6.0 and bundles runtime 2.6.0-alpha2, not the stable 2.5 series. See [new syntax](docs/SYNTAX_260.md), [Console](docs/CONSOLE.md) and [multitasks](docs/MULTITASKS.md).

## Usage

Grouped module imports and initialization are supported: `addm //Console, math//` followed by `#[Console, math]#.init()`.

Open a trusted folder and a `.lmno` file. Run with Ctrl+F5, check syntax with Ctrl+Shift+F5, or open the command palette with Ctrl+Shift+P and type `Lumino`. Run uses the native console; the syntax checker runs the native parser on a temporary copy (not the program). Diagnostics highlight the native parser token when byte-column and length are reported, even after Unicode characters. Older runtimes use a reported line or a uniquely identifiable token; errors without a position are explicitly labelled. Suggestions explain common alpha2 syntax changes; Ctrl+. offers safe type-name corrections for list/lst and long/int. Editing cancels pending checks and removes stale results; syntax checking is debounced by 600 ms and never executes the source program. No breakpoint debugger is included.

### Source modules

1. `Lumino: New Source Module (lmpkg-1)` — select a parent folder and name.
2. Edit the generated NAME.lmno and package.json. Run test.lmno (local module takes precedence).
3. `Lumino: Build Package` — produces NAME-VERSION.lmpkg.
4. `Lumino: Install Local Package` — choose the generated file.

### Native C++ modules

1. `Lumino: New Native Module (lmpkg-2)` — creates NAME.cpp, SDK headers, manifest, and test.lmno.
2. Install a matching C++23 toolchain (on Windows, MSYS2 UCRT64 GCC and Boost). Native modules must be built with a matching toolchain before packaging. The precise compiler, Boost and libstdc++ ABI must match. Set `lumino.compilerPath` if necessary. A compiler is not included.
3. `Lumino: Build Native Library` — compiles the template with g++ into NAME.dll (Windows) or NAME.so (Linux).
4. `Lumino: Build Package` — runs LPM build. It stamps the LPM ABI; actual compatibility is checked by the engine on import. Do not mix toolchains.
5. `Lumino: Install Local Package` and run test.lmno. The starter `twice(21)` should print 42.

If a package file already exists, LPM refuses to overwrite it. Increment the version, or remove only your own unshipped local build before rebuilding. Published versions should remain immutable. The installed module is shared across projects. The extension never publishes to GitHub automatically.

### LPM and lumWebsite

Commands: LPM Install, Uninstall, Update, Search, Package Information, List, Verify; Open Installed Packages Folder. The extension uses the engine's normal LUMINO_HOME and LPM_REGISTRY environment variables, not a separate package directory. The default on Windows is `%LOCALAPPDATA%/Lumino/packages`. Native code runs with your permissions, so review packages before installing. Install the separately distributed matching lumWebsite package, or use LPM when a compatible registry package is available. The standard runtime bundle does not preinstall lumWebsite.

The extension provides syntax highlighting, snippets, standard-library completions including OS.path, API methods, and simple discovery of source module declarations (heuristic, not a full language server). Installed native modules can be suggested by name; their arbitrary exported members cannot be inferred automatically. The native SDK is a private C++ ABI preview, not a stable plug-in interface. See the included documentation.

## Configuration

- `lumino.executablePath`: override native engine path.
- `lumino.lpmPath`: override matching LPM path.
- `lumino.compilerPath`: override g++ path.
- `lumino.checkOnType`: toggle parser diagnostics.

The old Python runtime is no longer used. Old list-style function arguments need migration to tuples. No automatic changes are made to your programs.

## Historical bundled runtime provenance (2.3-era build)

Engine source revision `d76ba796b58a53a804e643f28fd5a60c37a56569` from JJCookieLabs-Group/LuminoLanguage; Actions run 47675618024, artifact 15998692299. Verified source archive SHA-256 `15b424d8e1b8cc34f847f7f7e636e622ceca7e61f3353d6359cb1aa5b14da107`. Includes GCC shared runtimes from the upstream MSYS2 build; see `THIRD-PARTY-NOTICES.md`. This is a local development preview, not a Marketplace publication.

## String-to-value conversions

Use methods on a string, without importing a module:

```lmno
var raw:(string)='{"name":"Lumino","active":true,"items":[1,2,3]}'
var data:(dct)=raw.dict()
var items:(lst)="[1,2,3]".list()
var number:(int)="42".int()
var enabled:(bool)="false".bool()
var pair:(tuple)="(1,2)".tuple()
```

`.dict()` / `.dct()`, `.list()` / `.lst()`, `.tuple()`, `.set()`, `.bytes()`, `.int()`, `.float()`, `.bool()`, `.byte()`, `.char()`, `.complex()`, `.str()`, `.string()` and `.value()` are available. `.value()` infers the type of the parsed data. The canonical type names are `dct` and `lst`; collection declaration shortcuts `dict` and `list` are also available. JSON booleans/null and Lumino TRUE/FALSE/VOID are accepted. Tuples, sets, single-quoted data and nested literals are supported. `.bytes()` expects integers 0–255, `.complex()` accepts a number or a pair (real, imaginary), `.char()` requires one character, and `.bool()` accepts boolean literals or 0/1. Old `.int`, `.float`, `.bool`, `.str` and `.string` property conversions retain their previous semantics; in particular `.bool` uses truthiness, but `.bool()` parses text. No code, expressions, variable references or function calls are evaluated. Malformed input and type mismatches raise errors. Data parser limits: 1 MiB, depth 64, 10,000 nodes, 4,096 characters per numeric literal.

## Windows terminal PATH (2.3.2)

After installing or updating the VSIX, reload VS Code in a trusted local Windows x64 window. The extension adds its bundled `runtime/windows-x64` directory to the current user's PATH, without administrator rights, copying binaries, or using setx. New terminals launched from refreshed Windows Explorer can run `lumino` and `lpm` from any folder. Restart existing terminal hosts if necessary. The previous managed entry is replaced on extension upgrade; independently configured entries are preserved. Windows machine PATH entries may take precedence. `Lumino: Add Bundled Runtime to PATH` repairs the entry. `Lumino: Remove Bundled Runtime from PATH` removes the managed entry and disables automatic setup; use this before uninstalling. VS Code has no install/uninstall lifecycle hook for this action: setup runs on activation/startup, not merely when the VSIX file is copied. Remote hosts and untrusted workspaces are skipped.

## smanip (2.3.3)

Import `addm //smanip//`, initialize `smanip.init()`, and use `text.smanip.upper()` and other methods. See [SMANIP.md](docs/SMANIP.md).

## Running a single file

Open a saved `.lmno` file directly, without opening a folder, and choose Run Lumino or Ctrl+F5 in a trusted window. The runtime starts in the file's directory. The interactive terminal remains visible until Enter after the program exits. Stop closes an active Lumino terminal. Folder workspaces retain normal VS Code tasks. Restricted Mode remains enforced.


## Browser playground

The [2.4.51 playground](../playground/) edits and downloads .lmno examples but **does not execute** them. Use this extension or the Lumino CLI to run your program. The extension source itself is not a browser-based runtime.
