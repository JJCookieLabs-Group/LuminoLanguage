# Changelog

This file records notable changes to Lumino. Development entries describe the experimental language and local development builds; they do not imply that a GitHub release has been published.

## [Unreleased]

### Added

- String interpolation with `\f{expression}`, including variables, arithmetic and indexing.
- Example program and VS Code interpolation highlighting.

### Changed

- Renamed the core module from `lumcode` to `lumlan` throughout the interpreter, standard library and examples.
- Updated documentation and the example test script.

### Planned

- Complete class constructors and independent instances.
- Support user-defined `.lmno` modules and named loop targets.
- Develop `filemgr`, `graphics`, `graphics3d`, `lumGame` and `lumWebsite`.
- Expand regression testing and validate Windows builds and VS Code integration.
- Investigate a native C++ interpreter and C# 3D graphics backend.

## [2.0-dev] — Experimental

### Added

- New `.lmno` source file extension.
- Lexer, parser and Python-based execution engine.
- Explicit variable declarations, typed function parameters and default arguments.
- Lists, dictionaries, conversions, indexing and slicing.
- Logical and bitwise operations, including the `XOR` keyword.
- Exception handling and experimental class support.
- Initial standard modules: `lumlan`, `math`, `random` and `time`.
- Local Windows development pack with build scripts, icon and VS Code language configuration.

### Changed

- Reworked function declarations, calls and module initialization.
- Replaced the original main-code interface with `lumlan`.
- Simplified loop and control-flow syntax.
- Reserved `^` for comments and used `XOR` for bitwise exclusive OR.
- Consolidated date and time functionality into `time`, with text functionality intended to be part of `lumlan`.

### Known limitations

- Class support is incomplete.
- Custom module loading and named loop targets are not fully implemented.
- Standard module files currently rely on a native Python bridge.
- Windows executable and VS Code integration have not been fully validated.

## [1.0] — Prototype

- Initial custom syntax and Python interpreter prototype.
- Core console operations, variables, conditions and loops.
- Initial VS Code language support.
- Windows executable packaging experiments.

Historical release dates are not specified because they have not been verified.
