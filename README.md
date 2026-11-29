# Lumino

**A general-purpose, modular programming language with its own syntax and runtime.**

![Version](https://img.shields.io/badge/version-2.0--dev-blue)
![Status](https://img.shields.io/badge/status-experimental-orange)
![File extension](https://img.shields.io/badge/extension-.lmno-blueviolet)

Lumino is developed by JJCookieLabs. It aims to provide an expressive syntax and an extensible ecosystem for general programming, web applications, video games and graphics.

## Language example

```lmno
addm //lumlan//

lumlan.init()

var message:(string)="Hello World!"
lumlan.cprint("Message: \f{message}")
```

## Language features

Lumino 2.0 introduces:

- Explicitly typed variables and the flexible `any` type.
- Functions with default parameters and return types.
- Conditions, loops, lists and dictionaries.
- Logical operators (`AND`, `OR`, `NOT`) and bitwise `XOR`.
- Module imports, aliases and initialization.
- Block comments delimited by `^`.
- String interpolation using `\f{expression}`.
- Experimental exception handling and class support.
- VS Code syntax highlighting for `.lmno` files.

## String interpolation

Use `\f{expression}` inside a string to insert a value. The expression is evaluated in the current Lumino scope when the string is constructed. No Python-style `f` prefix is needed.

```lmno
addm //lumlan//
lumlan.init()
var value:(int)=42
lumlan.cprint("var: \f{value}\n")
lumlan.cprint("double: \f{value*2}\n")
```

Use `\\f{value}` inside a string to print the marker literally. Format specifiers are not currently supported. The core module is now named `lumlan`, replacing the earlier experimental name `lumcode`.

## Standard library and roadmap

| Module | Purpose | Status |
| --- | --- | --- |
| `lumlan` | Core functions, console and text manipulation | Experimental |
| `math` | Mathematical operations | Experimental |
| `random` | Random values | Experimental |
| `time` | Time, dates and timing | Experimental |
| `filemgr` | File and directory management | Planned |
| `graphics` | 2D drawing and graphics | Planned |
| `graphics3d` | 3D rendering | Planned |
| `lumGame` | Game development | Planned |
| `lumWebsite` | Website and web application development | Planned |

## Running Lumino

The experimental runtime is written in Python. Use Python 3.13 or later (the current math module uses functions introduced in Python 3.13). From the repository root, run an existing example:

```powershell
python lumino.py examples/test.lmno
```

To check syntax without executing:

```powershell
python lumino.py examples/guess.lmno --check
```

On Windows, run `compile.bat` to build `dist/lumino.exe` using PyInstaller, or `test.bat` to run the example tests. To develop the VS Code extension, open the `vscode/` folder in VS Code and press F5.

The repository includes the experimental interpreter, four standard library modules, examples, build scripts and VS Code configuration. Windows executable compilation and VS Code integration have not yet been validated.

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
