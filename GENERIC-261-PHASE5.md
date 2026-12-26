# Lumino 2.6.1 development — Phase 5, experimental Generic engine

The user required complex conditions and nested loops rather than function-only benchmarks, and requested trying a separate experimental rewrite if incremental optimizations were insufficient. The stable 2.6.0 branch and installers are unchanged. This is a development candidate, not a released runtime.

## Implementation

- Generic packed-integer foreach-to-list append and string membership/increment kernels are dynamically guarded. They retain ordered snapshots under aliasing and count the actual logical Generic bytecode work. UTF-8 grouping is identical to the existing runtime.
- A separate Generic scalar control-flow lowering reads private existing Generic bytecode, not typed recipes or the Optimized local VM. Dynamically resolve actual lexical bindings/types; lower supported integer/boolean expressions, nested for/while loops, declarations, multiple conditions with short circuit, break/continue, and scalar early return. Operate on shadow scalar registers and commit only written external bindings. On an unsupported shape, dynamic guard failure, overflow, or error, the original Generic interpreter executes from the unchanged entry state, preserving exact BigInt behavior/error/partial side effects. No user callbacks are admitted. Debug, external native and worker-control paths use the original executor.
- CFG-safe peephole compacts operand loads, arithmetic, stores and conditional truth jumps. Every source logical instruction retains its counter weight; no skipped computation, closed-form or benchmark-specific code. An actual scalar early return commits state and raises the established return signal.
- Bounded per-Runtime cache (16 plans, maximum 256 micro-ops per cached plan) retains immutable code owners but never a live lexical scope, scalar box or binding address across invocations. Every hit rebinds and type/constant checks actual current lexical variables; clear addresses on success, fallback, return and exception. Handles independent closures and eviction.
- The alternative binary/sink fusion variant showed no reliable speedup; the alternative templated mode-isolation dispatcher regressed both Generic and Optimized and was rejected. The selected engine keeps the existing Optimized dispatch and does not change public SDK ABI9.

## Correctness

Exact nominal source/header/include layout compiled locally. Focused phase 2–5 tests in Generic, Typed, Optimized and Generic with CLVS disabled; 350 independently generated randomized assertions per configuration (loops, composite branches, short circuit, overflow, repeated function plans and cache eviction); 253 runtime contracts, 720 differential assertions in each of four modes, six exact diagnostics, and 201 extreme runs/1122 assertions all pass. Six standalone control-flow benchmarks compare to independent Python oracles, and all six duel results agree.

## Local measurements

Five paired samples on one pinned cloud CPU, compared to exact phase 4. Full-duel medians and ranges (ms):

| Mode | Phase 4 | Phase 5 |
|---|---:|---:|
| generic | 7693.91 (7403.39–8015.74) | 4017.26 (3852.36–4156.51) |
| typed | 3829.62 (3672.47–3945.86) | 4487.72 (4044.96–5081.06) |
| optimized | 100.99 (98.29–107.23) | 99.89 (90.73–108.22) |

Complex control-flow, five paired samples; exact result, logical instruction counts and Generic loop counts match and Optimized-loop count is zero for both Generic engines.

| Program | Phase 4 Generic ms | Phase 5 Generic ms | Phase 4 Optimized ms | Phase 5 Optimized ms |
|---|---:|---:|---:|---:|
| compound_conditions | 75.961 | 11.375 | 2.124 | 2.060 |
| nested_for | 75.947 | 12.580 | 2.269 | 2.389 |
| while_break_continue | 210.591 | 13.644 | 2.543 | 2.787 |
| triple_nested | 318.984 | 14.113 | 2.950 | 2.714 |
| short_circuit | 84.935 | 16.573 | 2.401 | 2.710 |
| dependent_recurrence | 79.586 | 12.183 | 3.405 | 4.161 |

Selected microbenchmarks (five paired, 100000 iterations unless indicated):

| Case | Phase 4 Generic ms | Phase 5 Generic ms |
|---|---:|---:|
| while_int | 0.321 | 0.345 |
| for_int | 0.522 | 0.547 |
| int_recurrence | 16.983 | 6.489 |
| any_recurrence | 18.813 | 6.312 |
| branch | 27.230 | 7.826 |
| scope_decl | 33.940 | 6.397 |
| function_call | 40.109 | 43.329 |
| nested_function | 156.829 | 206.387 |
| foreach_copy | 112.302 | 0.562 |
| unicode_scan | 2.904 | 0.058 |

Supplementary paired repeats for noisy/default-Optimized tests (25 pairs, 15 for Generic functions):

| Case | Phase 4 ms | Phase 5 ms |
|---|---:|---:|
| dict_index | 1.188 | 1.551 |
| list_index | 1.191 | 1.553 |
| foreach_copy | 0.716 | 0.728 |
| unicode_scan | 3.544 | 3.675 |
| float_recurrence | 1.351 | 1.325 |
| list_append | 0.865 | 0.949 |
| function_call | 40.558 | 38.135 |
| nested_function | 138.116 | 172.603 |
| while_break_continue | 3.326 | 3.581 |
| short_circuit | 2.952 | 3.279 |
| dependent_recurrence | 3.419 | 3.782 |
| duel_optimized | 112.340 | 111.870 |

The full Generic duel is still seconds, not below 1 ms; complex loops and small collection/Unicode microcases have improved substantially. Some other workloads (notably repeated/nested function calls and the typed-only diagnostic mode) still need performance investigation; future phases focus on collection processing and general dynamic function/frame execution. The candidate must not be published as stable until cross-platform CI, Windows/Linux/WASM and non-regression are verified.

**Release guard:** the 25-pair Optimized duel is approximately unchanged (112.34 → 111.87 ms), but the repeated isolated integer dictionary/list index microbenchmarks still show about 30% slower medians (1.188 → 1.551 ms and 1.191 → 1.553 ms). Treat these as unresolved regressions even though the corresponding source-mode paths are unchanged. The typed-only duel is 3829.62 → 4487.72 ms. This experimental branch is intentionally not promoted to stable; subsequent work must investigate these regressions, while preserving the Generic speedup and correctness.
