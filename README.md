# Lumino

**A general-purpose, modular programming language with its own syntax and runtime.**

![Version](https://img.shields.io/badge/version-2.0--dev-blue)
![Status](https://img.shields.io/badge/status-experimental-orange)
![File extension](https://img.shields.io/badge/extension-.lmno-blueviolet)

Lumino is developed by JJCookieLabs. It aims to provide an expressive syntax and an extensible ecosystem for general programming, web applications, video games and graphics.

## Language example

```lmno
addm //lumcode//

lumcode.init()

var message:(string)="Hello World!"
lumcode.cprint(message)
```

## Language features

Lumino 2.0 introduces:

- Explicitly typed variables and the flexible `any` type.
- Functions with default parameters and return types.
- Conditions, loops, lists and dictionaries.
- Logical operators (`AND`, `OR`, `NOT`) and bitwise `XOR`.
- Module imports, aliases and initialization.
- Block comments delimited by `^`.
- Experimental exception handling and class support.
- VS Code syntax highlighting for `.lmno` files.

## Standard library and roadmap

| Module | Purpose | Status |
| --- | --- | --- |
| `lumcode` | Core functions, console and text manipulation | Experimental |
| `math` | Mathematical operations | Experimental |
| `random` | Random values | Experimental |
| `time` | Time, dates and timing | Experimental |
| `filemgr` | File and directory management | Planned |
| `graphics` | 2D drawing and graphics | Planned |
| `graphics3d` | 3D rendering | Planned |
| `lumGame` | Game development | Planned |
| `lumWebsite` | Website and web application development | Planned |

## Running Lumino

The experimental runtime is written in Python. Once the runtime and modules are available locally, run:

```powershell
python lumino.py main.lmno
```

To check syntax without executing:

```powershell
python lumino.py main.lmno --check
```

The Windows development pack also includes a PyInstaller build script and VS Code extension configuration. These files are not yet published in this repository.

## Development roadmap

- Stabilize the Lumino 2.0 grammar and interpreter.
- Complete classes, custom modules and error handling.
- Develop the standard library and automated tests.
- Explore a native C++ runtime for improved performance.
- Explore a C# graphics3d backend and native interoperability.

The native runtime and graphics backends are design goals, not completed features.

## Version history

See [CHANGELOG.md](CHANGELOG.md).

## Project status

Lumino is currently under active experimental development. Syntax, APIs and implementation details may change before a stable release. No public release or license is announced here.
