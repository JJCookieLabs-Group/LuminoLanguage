## 2.4.56 — CLVS Compact / LCE

- Pure integer call frames, guarded recursion and fast defaults.
- Compact integer collections, native register loops, and 16-byte mixed scalar loop values.
- Dense and open-addressed indexes; UTF-8 string indexing and string-list loop specialization.
- Legacy fallback and regression tests for aliases, BigInt and SDK exposure.

## VS Code 2.4.55

- Fixed-size C++ array storage for CLVS tuples, including typed tuples.
- Direct sequence views for LVM and generic tuple reads, comparisons, length and search.
- Preserve legacy SDK virtual vector access through one-time materialization.

## VS Code 2.4.54

- CLVS ordered hash indexes for scalar dictionary keys and set members.
- No-copy list and tuple membership; typed integer list and tuple-read LVM specialization.
- Retain linear fallback for composite keys and native extensions, and the previous syntax.

## VS Code 2.4.53

- Typed or mixed list, tuple and set declarations, untyped dict declarations.
- Short const/tmp/global declarations, explicit control targets, .default(), single-argument shorthand and smanip.encode().
- Retain previous syntax and runtime ABI.

## VS Code 2.4.51

- Run standalone .lmno files without opening a folder; use a real interactive terminal in the file directory when no workspace folder owns that directory.
- Keep workspace tasks, trust checks, save-before-run, Stop, and output visible until Enter.
- Bundled native runtime remains 2.4.5 (ABI v5); extension-only fix.

## VS Code 2.3.3

- Integrated smanip namespace, completion, hover and documentation.

# Changelog

## VS Code 2.3.2

- Automatically register the bundled Windows runtime in the user PATH on trusted local startup.
- Refresh the managed entry on updates; add repair/removal commands and opt-out setting.
- Keep the 2.3.1 native engine and LPM binaries unchanged.

## String conversions / VS Code 2.3.1

- Added safe string-to-value conversions including `.dict()`, `.list()` and `.value()`.
- Retained legacy scalar conversion properties and existing native ABI.
- Added completion, snippets and regression tests.

## 2.3.0 (development preview)

- Native C++17 Lumino 2.3-dev3 and LPM 0.2.0-dev1 for Windows x64, with matching runtime DLLs and optional lumWebsite package.
- Module source and native C++ scaffolds, SDK, native compiler command, LPM build/install/verify commands.
- Native parser diagnostics, updated OS and installed source-module suggestions, snippets, docs.
- Removed Python runtime setup. Linux/external environments use configured native tools.
