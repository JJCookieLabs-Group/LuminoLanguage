# Lumino 2.1 — Python edition

> Historical source snapshot for the `python-2.1-lumino` branch; not a current release or a stability guarantee.

`Lumino` · `Python runtime` · `Historical branch` · `.lmno`

[Language reference](LANGUAGE.md) · [Programming guide](Guide-Lumino.md) · [Examples](examples/) · [Changelog](CHANGELOG.md)

## Downloads

- **[Download this historical source snapshot (.zip)](https://github.com/JJCookieLabs-Group/LuminoLanguage/archive/e51e04ec212a87f0e0c1d6056479ab986e4df854.zip)** — pinned to the original source commit; build instructions below.
- [Official Lumino website and current downloads](https://luminolanguage.github.io/) · [Windows runtime installer](https://luminolanguage.github.io/installer.ps1) — newer version, separate from this branch.
- [GitHub Actions](https://github.com/JJCookieLabs-Group/LuminoLanguage/actions) — historical build status; artifacts can expire.

## Package documentation

[FILEMGR.md](docs/packages/FILEMGR.md)

## Historical usage and build notes

The original branch documentation follows. Historical version labels, CI claims and feature limitations reflect the original snapshot, not fresh validation.

A general-purpose modular programming language by JJCookieLabs.

**Write. Run. Create.** Explore a distinctive syntax, typed variables, modular libraries and an interactive console.

[Language reference](LANGUAGE.md) · [Examples](examples/) · [Changelog](CHANGELOG.md) · [VS Code extension](https://marketplace.visualstudio.com/items?itemName=jjcookielabs.lumino-syntax)

## Native engine — Lumino 2.3-dev1 (C++17)

**Development preview:** the native engine runs without Python. Its source, documentation, examples and Windows build workflow are on the [native-2.3 branch](https://github.com/JJCookieLabs-Group/LuminoLanguage/tree/native-2.3).

[Native engine documentation](https://github.com/JJCookieLabs-Group/LuminoLanguage/blob/native-2.3/NATIVE.md) · [Windows builds (GitHub Actions)](https://github.com/JJCookieLabs-Group/LuminoLanguage/actions)

The native preview supports five built-in modules; lumWebsite, HTTP and the API client have not been ported yet. This historical branch preserves the Python 2.1 source. The Marketplace extension has its own version and release cycle.

## Try the number guessing game

A small interactive program demonstrating typed variables, selective module imports, loops, conditions and string interpolation.

```powershell
python lumino.py examples/guessing_game.lmno
```

[Read the source](examples/guessing_game.lmno). Lumino is experimental; feedback and reproducible bug reports are welcome through GitHub Issues.

## Run (Python 3.13 or later)

```powershell
python lumino.py examples/test.lmno
python lumino.py examples/guess.lmno --check
python lumino.py examples/interpolation.lmno
```

On Windows, run `compile.bat` to build `dist/lumino.exe` using PyInstaller. Run `test.bat` to execute the examples. Open the `vscode` directory in VS Code and press F5 to launch the extension development host.

## Command-line interface and interactive console

After building on Windows, use PowerShell from the project directory:

```powershell
& ".\dist\lumino.exe"
& ".\dist\lumino.exe" "examples\test.lmno"
& ".\dist\lumino.exe" "examples\guess.lmno" --check
& ".\dist\lumino.exe" --version
```

Without a filename, Lumino opens a persistent interactive shell (`>>>`). Incomplete blocks continue at `...`. Enter `exit()` or `quit()` to exit; Ctrl+C cancels the current input. A blank line cancels an incomplete statement. On Windows, Ctrl+Z followed by Enter sends EOF. With a filename, Lumino executes the file and exits without pausing. The same interface is available via `python lumino.py`.

## Example

```lmno
addm //lumlan//
lumlan.init()
var value:(int)=42
lumlan.cprint("var: \f{value}\n")
lumlan.cprint("double: \f{value*2}\n")
```

The core module is now `lumlan`, not `lumcode`. Interpolation evaluates Lumino expressions in the current scope when the string is constructed. Use `\\f{value}` for a literal marker. Advanced format specifiers are not supported.

## New in 2.1

The `int` type supports arbitrary-precision integers, like Python, without a fixed 32-bit or 64-bit limit. No separate large-integer type is needed. Python's decimal integer-string conversion safeguards still apply.

```lmno
var MAX:(const int)=100
var x(tmp int)=0
x++
for (i:(int)=0,i<3,i++):{x+=2}
```

Use `python lumino.py docs` for the reference, `python lumino.py new myproject` to scaffold a project, and `python -m unittest discover -s tests -v` for regression tests.

Use `lst` (not `list`), `/%` for floor division, uppercase bitwise operators (`BAND`, `BOR`, `XOR`, `BNOT`, `LSHIFT`, `RSHIFT`), and targeted loop controls such as `break:<"while">`. Named functions are called with `function("name",[arguments])`; functions returning no value declare `return:(VOID)`. Ternary expressions, `range()`, `repeat` and `do while` have been removed.

## Module loading

```lmno
addm //math//
var result:(float)=from #math# use {function("sqrt",[25])}
var pi:(float)=from #math# use {pi}
math.init()
assert(math.sqrt(36)==6)
```

`addm` registers only. `.init()` loads all members and retains state. `from ... use` without initialization loads only the requested member and necessary dependencies in an isolated temporary scope. Python-native libraries may remain cached; see [LANGUAGE.md](LANGUAGE.md) for limitations.

## Standard library

- `lumlan`: core language and console
- `math`: mathematical functions
- `random`: random numbers and choices
- `time`: time, dates and timing
- `filemgr`: 34 file, directory, binary and path functions (see [FILEMGR.md](docs/packages/FILEMGR.md))

Lumino 2.1 adds experimental classes with independent instances, constructors and single inheritance, custom modules, modifiers, type inference, short functions, extra types, operators and control flow. See [LANGUAGE.md](LANGUAGE.md) for all syntax and limitations. Planned modules include `graphics`, `graphics3d`, `lumGame` and `lumWebsite`. The C++ runtime and C# graphics backend are future goals. Windows compilation and the VS Code extension have not been tested in their native environment.

See [CHANGELOG.md](CHANGELOG.md) and the [GitHub repository](https://github.com/JJCookieLabs-Group/LuminoLanguage).

---

**Tags:** `lumino` · `programming-language` · `historical` · `package-manager` · `python` · `scripting`
