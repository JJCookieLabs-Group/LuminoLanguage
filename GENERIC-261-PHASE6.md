# Lumino 2.6.1 development — Phase 6, dynamic Generic frames and collection processing

This is an experimental engine on the dedicated development branch. Stable 2.6.0 and installers remain untouched. No typed/Optimized recipe is used by the new Generic paths.

## Implementation

- Eligible nonescaping ordinary Generic functions execute their existing bytecode through dynamic boxed local slots instead of creating lexical Scope/map nodes for each call. A bounded private compile-plan cache retains function code only (no actual lexical scope, binding pointer, object or argument). Actual runtime values, aliases, parameter/return checks, ordinary calls and collection member operations are preserved. Unsupported shapes fall back before execution; once a boxed-frame plan runs, errors and externally visible mutations are never replayed. Debug, workers and external native SDK paths retain the established executor.
- Pure scalar counted-search loops use dynamically guarded primitive operations, including nonnegative remainder predicates and checked accumulation. Every iteration/condition, update and comparison is executed; overflow resumes original semantics at a completed iteration boundary. The register-frame search lowering also handles early scalar returns and boxed fallback. This is general control-flow specialization, not a prime-number or benchmark recognizer.
- Generic set construction guards the actual builtin identity, supports packed integer and string-group conversion, and uses a bounded cache of 128 primitive ASCII boxes. String/collection membership foreach count has a pure dynamically guarded kernel and ordinary checked fallback.
- A pure, nonescaping local set-to-list copy pipeline may omit its temporary set container only if the entire bytecode pattern proves no other use or observer, and only with the actual builtin and packed input. Each input is processed, deduplicated and returned in first-seen order; no precomputed answers or benchmark/function-name matches. The returned list is independent and honors its original element type. Mixed/overridden builtin cases retain the ordinary frame execution.
- A line-location regression in early search/frame experiments was fixed and is covered by expanded error/mutation tests. Public SDK ABI9 and the Optimized algorithms remain unchanged.

## Correctness

Exact nominal C++/header/include layout built locally. All focused phase 5/6 tests in Generic, Typed, Optimized, Generic CLVS-off; 350 independent randomized assertions in each of four modes, 253 runtime contracts, 720 differential assertions x4, six exact phase 3 diagnostics, 201 extreme runs/1122 assertions, and 12 exact frame diagnostics/partial mutation scenarios x4 against phase 5 pass. Includes lexical closure/cache eviction, early return, overflow/BigInt, aliasing, custom builtin shadowing, empty/large/mixed collections and ordered deduplication.

## Local measurements

Five paired samples on one pinned cloud CPU, exact nominal engines, compare phase 5→phase 6:

| Mode | Phase 5 median (min–max), ms | Phase 6 median (min–max), ms |
|---|---:|---:|
| generic | 4441.11 (4303.31–5254.55) | 772.00 (721.04–888.38) |
| typed | 5227.61 (4961.65–5651.54) | 5238.68 (4905.18–5758.60) |
| optimized | 106.92 (94.03–130.45) | 126.51 (117.47–127.14) |

All six duel outputs and logical Generic instructions/loop counts are identical: 167,530,289 logical instructions, 370,006 generic loops, zero optimized loops. The Generic full duel has crossed below 1 second, not below 1 millisecond.

| Six complex flow tests | Phase 5 Generic ms | Phase 6 Generic ms | Phase 5 Optimized ms | Phase 6 Optimized ms |
|---|---:|---:|---:|---:|
| compound_conditions | 18.325 | 17.481 | 2.942 | 2.678 |
| nested_for | 17.851 | 15.021 | 3.794 | 2.774 |
| while_break_continue | 15.958 | 18.485 | 4.083 | 3.037 |
| triple_nested | 15.486 | 15.431 | 3.173 | 3.432 |
| short_circuit | 15.676 | 15.853 | 2.773 | 2.385 |
| dependent_recurrence | 13.931 | 12.188 | 3.514 | 3.383 |

Selected Generic microbenchmarks (five paired):

| Case | Phase 5 ms | Phase 6 ms |
|---|---:|---:|
| for_int | 0.758 | 0.055 |
| while_int | 0.736 | 0.694 |
| int_recurrence | 9.430 | 10.387 |
| scope_decl | 6.706 | 5.777 |
| function_call | 51.911 | 44.524 |
| nested_function | 242.372 | 205.676 |
| foreach_copy | 0.518 | 0.549 |
| unicode_scan | 0.061 | 0.075 |
| class_method | 38.572 | 37.084 |
| mixed_any | 156.636 | 179.519 |

Supplementary repeats (Phase 4→Phase 6, 25 pairs for Optimized and 15 for Generic functions):

| Case | Phase 4 ms | Phase 6 ms |
|---|---:|---:|
| dict_index | 1.437 | 1.474 |
| list_index | 1.325 | 1.074 |
| foreach_copy | 0.757 | 0.825 |
| unicode_scan | 3.730 | 3.857 |
| float_recurrence | 1.603 | 1.398 |
| list_append | 0.828 | 0.846 |
| function_call | 40.854 | 39.999 |
| nested_function | 163.358 | 205.799 |
| while_break_continue | 3.585 | 3.250 |
| short_circuit | 3.223 | 2.934 |
| dependent_recurrence | 3.817 | 3.954 |
| duel_optimized | 117.700 | 128.590 |

**Release guard:** The previous Optimized integer list/dictionary index micro-regressions are largely gone on the supplementary same-machine paired run, but default Optimized duel 117.70→128.59 ms (~9.3%) and nested Generic function micro performance remain unresolved. The direct five-pair Optimized duel also shows slowdown. This is a version for development testing only; Optimized validation still required before stable release. Linux local only; Windows/Linux GitHub checks and WASM verification pending.
