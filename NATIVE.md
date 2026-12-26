# Lumino Native development notes

Branch snapshot: native-2.4.51-lvm (VS Code extension 2.4.51). C++17. Started from the 2.1 native prototype, migrated to 2.2 tuple declarations and function calls. No CPython dependency at runtime.

## Supported behavior

- Lexing, parsing, expression evaluation, typed variables and const/tmp/global modifiers.
- Arbitrary precision signed integers (limited by memory and operation-specific bounds), floating point, basic complex numbers, lists, dictionaries, tuples, sets and bytes.
- Functions with default parameters, recursion, classes and single inheritance; target-specific loop control; console and REPL.
- Standard modules registered with addm. Full initialization retains members; a selective import from an uninitialized module uses a temporary scope. Custom module declarations are evaluated on demand. Standard native functions are implemented directly in C++; a transient native registry may construct unused function wrappers even on a selective import. Native state such as the random generator is runtime-wide. References held by closures can keep scopes alive, and reference cycles are not collected yet.
- File manager: all 34 names implemented. See docs/packages/FILEMGR.md for interface and native differences.

## Known gaps

- lumWebsite is an external LPM native package; see docs/packages/WEBSITE.md and docs/packages/API.md. Local server callbacks run natively; HTML export is static. General named call arguments, automatic cookie processing and custom API routes remain incomplete.
- Unicode identifiers/case conversion and Windows argument paths are not fully compatible. Use UTF-8 files and preferably ASCII paths for the preview. String length/indexing handle basic UTF-8 codepoints, but not every text operation follows Python semantics.
- Complex number behavior, floating formatting, math domain errors and some optional parameters are not fully equivalent to Python. Random sequences are not identical to Python's.
- Module/member loading has no OS-level unloading: external native libraries remain loaded until process exit. Custom modules with arbitrary executable top-level statements require .init(). Standard native .lmno wrapper files are included for reference; they are not executed by this build.
- File manager timestamps currently have seconds precision, move uses rename (same filesystem), glob supports *, ? and **, not bracket character classes. Filesystem error classes and symlink behavior are platform-dependent. Text input does not validate UTF-8 strictly. Destination checks do not protect against concurrent filesystem changes. Do not treat this interpreter as a sandbox.
- The extension sources in this branch use version 2.4.51 and support running a single saved .lmno file outside a workspace. Distribution and Marketplace publication status must be checked separately.

## Verification

Linux x86-64: 35 native CLI tests and 13 CTest checks passed (overlapping suites, not 48 independent features). Python is used only as an optional test harness, never by the C++ engine. Dev2 Windows CI succeeded. Check current Windows CI status in GitHub Actions. This documentation does not assert new measured benchmark results.
