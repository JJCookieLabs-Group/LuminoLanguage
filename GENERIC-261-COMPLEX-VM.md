# Lumino 2.6.1 experimental engine — complex multi-mode audit

Local Linux audit of exact phase 6 candidate (commit d6e2436007bfdb25ff2fa93ef281c65ad42d07c7) and phase 5 baseline. Eleven original programs combine actual nested collections, recursion, classes, closures, Unicode, BigInt, exceptions, matrix arithmetic, graph traversal, and worker communication. Independent Python-generated oracles or explicit expected assertions, seven configurations (baseline Generic/Optimized, candidate Generic/Typed/Optimized/Generic CLVS-off/Optimized CLVS-off), three runs each: **231/231 successful**. Timings are local medians and not general language rankings.

| Workload | Phase 6 Generic ms | Phase 6 Optimized ms | Optimized loops | Local calls |
|---|---:|---:|---:|---:|
| matrix_nested_lists | 13.798 | 14.145 | 24 | 0 |
| graph_bfs_dict_set | 1.228 | 1.153 | 0 | 0 |
| recursive_merge_sort | 22.010 | 26.851 | 0 | 0 |
| memoized_bigint_recursion | 4.793 | 7.141 | 0 | 0 |
| objects_closures_aliases | 10.806 | 9.407 | 0 | 0 |
| nested_copies_cycles | 0.098 | 0.077 | 0 | 0 |
| unicode_histogram | 8.618 | 9.450 | 0 | 0 |
| bigint_mixed_arithmetic | 0.330 | 0.446 | 0 | 0 |
| nested_errors_finally | 1.373 | 1.162 | 0 | 0 |
| optimized_and_fallback | 11.628 | 16.266 | 1 | 1 |
| workers_cow_channels | 6.118 | 1.443 | 1 | 0 |

Optimizer mode was verified through rescon.vm_enabled() and actual optimized loop/local-call counters. Unsupported dynamic shapes correctly use the generic fallback; a zero optimized-loop counter for some cases is not a correctness failure. Performance varies by workload; some fallback-heavy tests are slower in Optimized mode. This audit does not replace the separate non-regression benchmarks or cross-platform release checks.

## Stress / concurrency

35 existing advanced conformance runs (five VM/CLVS configurations), plus fifteen high-scale task snapshot/COW runs (five configurations, three repeats): **50/50 successful**. Covers loop control, try/finally, virtual/local calls, legacy compatibility, pooled workers, channels, cancellation, and mutation isolation. The CLVS-on stress uses 8 workers and 200,000 integers; CLVS-off uses a deliberately smaller 5,000 elements. All 8 worker sums, modified first elements, original root list and output order verified.

| Mode | Elements per worker | Workers | Median time ms |
|---|---:|---:|---:|
| generic | 200000 | 8 | 65.77 |
| typed | 200000 | 8 | 32.02 |
| optimized | 200000 | 8 | 24.57 |
| generic_unpacked | 5000 | 8 | 21.58 |
| optimized_unpacked | 5000 | 8 | 19.60 |

Combined: **281/281 passes**. Local correctness confirmation, not a stable-release guarantee. The two suites now run as part of the development CI.
