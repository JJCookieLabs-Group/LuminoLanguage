# Changelog

## [2.1-dev] — Experimental

### Selective module loading

- `addm` now registers modules without executing them.
- `.init()` fully initializes a module once; `from ... use` resolves only the requested member and its dependencies in a temporary scope if the module is not initialized.
- Added eight regression tests and an example. Documented custom-module and CPython memory limitations.

### File management

- Added `filemgr` with 34 functions for text, binary data, files, directories and paths.
- Added a native standard-library backend, reference, example and integration tests.

### Syntax revision

- Removed `list` (use `lst`), ternary expressions, `range()`, `repeat` and `do while`.
- Floor division is now `/%`; bitwise operators are `BAND`, `BOR`, `XOR`, `BNOT`, `LSHIFT`, `RSHIFT`.
- `break` and `continue` require a quoted loop-kind target in angle brackets.
- Functions use `return:(VOID)` or bare `return` in the header for no result, plain `return` in the body and `function("name",[arguments])` for named calls.
- Updated examples, tests, language reference and VS Code grammar.

### Earlier 2.1 development

- Removed the redundant `long` type; `int` supports arbitrary-precision integers.
- Added regression tests for large integer arithmetic and removal of the old type.

- Added `const`, `tmp`, `global` modifiers and inferred declarations.
- Added class instances, constructors, `self`, single inheritance and user modules.
- Added extra data types, enum, lambda, collection and string methods.
- Added increment/decrement, compound and parallel assignment, short functions and return.
- Added switch, assert, raise and exit.
- Added run/check/new/docs commands, language reference, examples and regression tests.
- Updated VS Code grammar and Windows build script.

## [2.0 terminal] — Experimental

- Added a persistent interactive console, multiline input, `exit()` and `quit()` shell commands.
- Added `--version` and explicit console-mode Windows packaging.
- File execution returns directly to the calling terminal without a pause.

- Renamed `lumcode` to `lumlan` throughout the runtime, standard library and examples.
- Added string interpolation with `\f{expression}`, including variables, arithmetic and indexing.
- Added an interpolation example, VS Code highlighting and an updated test script.

## [2.0-dev] — Experimental

- New `.lmno` extension, lexer, parser and Python runtime.
- Typed variables, functions, default arguments, control flow, lists and dictionaries.
- Logical operators and bitwise `XOR`.
- Initial exception handling and partial class support.
- Standard modules, Windows build scripts and VS Code support.

## [1.0] — Prototype

- Initial syntax, Python interpreter, console, variables, conditions and loops.
- Initial VS Code support and Windows executable packaging.

Planned: advanced class features, named loops, generators, async, expanded standard library, package manager, debugger, formatter, C++ runtime and C# 3D graphics. No release dates are asserted.
