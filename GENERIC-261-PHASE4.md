# Generic VM 2.6.1 development — Phase 4 candidate

Guarded generic bytecode superinstructions. The generic interpreter fuses eligible counted loops after dynamic lexical/type guards. It executes each iteration and preserves logical generic instruction counts. It neither enables the typed/local VM nor replaces a loop with a closed-form result. Unsupported shapes, non-small-int values, resolvers, debugging, worker resource controls, and native plugins retain the established path. An overflowing operation flushes only completed iterations and resumes the original interpreter at the exact iteration boundary.

Also added checked small-integer shifts with exact BigInt fallback, streaming UTF-8 snapshot iteration for safely reusable foreach scopes, and direct no-argument list pop with the established error and depth checks. Public SDK ABI9 and stable main/installers are unchanged.

## Measurements

Seven paired pinned-CPU microbenchmark samples, medians (milliseconds):

| Generic workload | Phase 3 | Phase 4 | Logical instructions | Optimized loops |
|---|---:|---:|---:|---:|
| while_int, 100000 iterations | 7.5102 | 0.3171 | 500056 | 0 |
| for_int, 100000 iterations with accumulation | 8.3689 | 0.7833 | 700058 | 0 |

An independent five-pair run measured 5.842 → 0.329 ms and 8.185 → 0.667 ms. The two Generic workloads are now below 1 ms locally. This is not a claim that the full duel is below 1 ms.

Five paired full-duel samples (same pinned CPU, matching six outputs):

| Mode | Phase 3 median (min–max), ms | Phase 4 median (min–max), ms |
|---|---:|---:|
| Generic | 8951.50 (8396.80–9489.19) | 8427.57 (7700.71–9723.94) |
| Typed | 4348.28 (3585.42–4571.01) | 4173.24 (3681.22–4292.50) |
| Optimized | 109.91 (98.08–122.54) | 106.01 (102.15–116.47) |

Generic full duel remains 8.43 s. Optimized showed no median slowdown. The candidate passed the 253 runtime contracts, 201 extreme runs/1122 assertions, 720 differential assertions in four VM/CLVS configurations, targeted frame/call tests, six diagnostic cases, and focused phase 4 tests with CLVS on and off. Cross-platform CI is required before release. Stable 2.6.0 remains untouched.
