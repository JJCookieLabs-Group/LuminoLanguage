# Lumino 2.6.1 — Typed VM experimental optimization

Base: exact engine candidate 394b6dc45960e02b3619a8e40fe33690dfcf289e (the engine in perf-generic-2.6 validation commit fd1fedc...). Stable/main, VSIX, packaging and repositories unchanged. This is a local Linux candidate only; Windows/WASM rebuild and test required before release.

## Changes

- Typed-only reusable scalar register Plan: bounded 64-entry thread-local weak-recipe cache. Every invocation validates lexical binding types, const status, current actual numeric types, and rebinds addresses. The cache retains no scope, boxed runtime values, native closures or addresses between runs. Calls, indexed/collection/string operations, wide constants and unsupported shapes decline. Normal typed path remains available, including arbitrary precision fallback. No user-call memoization.
- Typed instruction-level modulus/branch/return native kernel: exact register instruction shape, positive counter, monotonic positive step and overflow bound; actual modulus evaluated for each counter, no hardcoded names or input. Incompatible values use original typed execution.
- Typed instruction-level Unicode group membership/count: exact typed StrGetChar/StrMove/SetContainsString or StrContains plus checked integer update/counter. Actual UTF-8 byte-group rule; ASCII membership table, non-ASCII group lookup, overflow fallback. Never skips inspected characters or memoizes results.
- Typed packed-int collection operations: reuse existing immutable structural fusion descriptors (unique-list or fresh-list rank pipeline), guard parameter contracts, packed values, actual lexical set builtin identity and actual pure callee. Execute only the low-level collection kernels and order-statistic selection, not execute_local or Generic frame. Fresh result/no alias or mutation of source. Unsupported/mixed/overridden/error paths decline. Counters attribute specialized typed loops and rapid calls, not local-register calls.
- Generic and Optimized mode dispatch unchanged, and workers/debug/native external sessions exclude these Typed-only paths.

## Original 6-case duel, five randomized paired runs per mode

| Mode | Base median ms | Candidate median ms | Ratio |
|---|---:|---:|---:|
| Generic | 715.20 | 624.43 | 1.145 |
| Typed | 4279.69 | 832.22 | 5.142 |
| Optimized | 108.99 | 108.46 | 1.005 |

Other-mode differences should not be attributed to Typed changes: the sample includes system noise and code layout effects. No measured regression in this paired workload.

| Typed case | Base ms | Candidate ms |
|---|---:|---:|
| is_prime |649.60|265.71|
| remove_duplicates |811.79|95.88|
| second_smallest |954.74|94.24|
| countdown_even |90.14|50.47|
| count_vowels |858.40|188.99|
| second_largest |998.76|95.52|

All six exact outputs verified on all 30 runs. Full logs duel-final.json and duel-final.log.

## Validation

- New guards and existing collection, rank, Unicode and BigInt count suites: 16/16 across Generic, Typed, Optimized, Typed CLVS off.
- 12 exact mutation/diagnostic cases in all four existing modes.
- 350 independent randomized control-flow assertions in all four modes.
- 253 runtime-contract invocations.
- 720 independent differential assertions in all four modes, local-mode counters still zero under Typed.
- 3960 RC4 independent oracle assertions (legacy mode enabled, 1320 each across 3 modes). The first invocation with legacy unset failed at expected removed-syntax module import; correct legacy invocation all passed.
- 6 targeted diagnostic checks.
- 50 integration/stress runs incl pooled workers/COW/channels/cancellation.
- Cross-platform Windows/WASM pending.

Patch: typed261.patch (three engine files only); additional focused test typed-cache-guards.lmno. Baseline binary base/lumino; final candidate binary candidate/lumino-final. Build:

    cd candidate
    g++ -std=c++23 -O2 -flto=auto -ffunction-sections -fdata-sections -DLUMINO_COMPACT_BUILD=1 -DLUMINO_LAZY_CRYPTO=1 -I../../generic261-dev/deps/boost/usr/include lumino.cpp -pthread -ldl -Wl,--gc-sections -o lumino-final
- 231/231 complex workload runs (11 workloads, 7 mode/config combinations, 3 samples). All independent expected outputs match.
