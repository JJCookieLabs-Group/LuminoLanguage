# Lumino 2.5.2 development — typed LVM performance
This branch builds on native-2.5.1. The release version and VSIX packaging are unchanged until the next release is validated.

- Integer functions consisting of a pure return expression can read typed integer lexical captures. A restricted conditional return (one if/else or if/return followed by return) can also be inlined. The plan uses binding identity, not caller-local variable names, and shares registers with assignments to the same lexical binding.
- String register indexing caches ASCII classification and UTF-8 character boundaries until the register is written. Existing grouping and negative-index behavior are preserved.
- Integer/string foreach over eligible named lists, tuples, or strings uses a snapshot and the typed loop engine. Unsupported iterators, shadowed locals, complex bodies, and other types use generic execution.
- Integer membership in eligible sets, dictionaries, and integer sequences and string-key dictionary membership can use typed instructions. A direct dictionary keys().contains() test need not allocate the intermediate list.
- No-argument VOID instance methods containing exactly one literal integer field update can be lowered to register arithmetic, after verifying the receiver, lexical self, field type, and mutability. Aliases share the same field register.
- OR branches short-circuit directly, without constructing temporary boolean values.

These optimizations deliberately fall back when a typed plan cannot prove its assumptions. They do not introduce general-purpose JIT compilation or arbitrary class-method inlining.

Tests: `ctest --test-dir build --output-on-failure`; `python tests/benchmarks/audit_lvm.py dist/lumino.exe --require-optimized`. The latter runs 27 workloads three times each, checks the answers and reports median seconds and loop counters. The native regression test also runs with the typed VM disabled and with CLVS disabled.
