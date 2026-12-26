# Generic VM control-flow benchmark

Independent Python oracles verify the result of six top-level Lumino programs. No user-defined function is called in timed loops; only timer/counters and assertion/output outside measurement. Each mode is measured in five paired samples on a pinned CPU, no printing in the measured workload. AND/OR/NOT includes short-circuit conditions that would otherwise divide by zero. The three nested cases exercise actual control flow, including loop-local names, break and continue. Both forced Generic modes assert zero optimized-loop counts.

| Case | Expected | Stable 2.6.0 Generic ms | Phase 4 Generic ms | Phase 4 Optimized ms |
|---|---:|---:|---:|---:|
| compound_conditions | 2017663 | 81.160 | 80.871 | 2.167 |
| nested_for | 8788818 | 78.690 | 79.326 | 2.362 |
| while_break_continue | 1199316 | 200.466 | 231.176 | 2.913 |
| triple_nested | 1087463 | 297.539 | 337.926 | 3.111 |
| short_circuit | 220782 | 80.450 | 87.767 | 2.681 |
| dependent_recurrence | 883452 | 69.364 | 70.194 | 3.480 |

Complex loops are still a bottleneck, unlike the fused simple loops. Some cases are slower than stable; do not claim a general Generic speedup. The incremental phase3→phase4 paired repeat below helps separate the counted-loop changes from earlier phases and measurement noise.

| Case | Phase3 Generic ms | Phase4 Generic ms | Phase3 Optimized ms | Phase4 Optimized ms |
|---|---:|---:|---:|---:|
| compound_conditions | 95.288 | 92.457 | 2.446 | 2.447 |
| nested_for | 72.136 | 77.343 | 2.409 | 2.229 |
| while_break_continue | 237.611 | 226.320 | 2.715 | 2.717 |
| triple_nested | 380.593 | 379.529 | 3.222 | 3.869 |
| short_circuit | 84.413 | 90.781 | 2.581 | 2.970 |
| dependent_recurrence | 69.611 | 72.575 | 3.508 | 3.156 |

Run the test independently: `python tests/benchmarks/benchmark_control_flow.py BASELINE CANDIDATE --samples 5`. The output JSON includes all samples and logical instruction/loop counts. The CI now includes this suite to catch regressions.
