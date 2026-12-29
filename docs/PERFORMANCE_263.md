# Lumino 2.6.3 performance validation

The reference was the unmodified `native-2.6.3-lmc` commit
`9dacd8a4e81c5465cf2a230f291e1d9f009b3505` (2.6.3-dev2).
The candidate used the same Linux x64 GCC 14.2 C++23, Boost and -O1 build flags.
Runs were alternated in reproducible randomized order, with one warmup and five
recorded runs per engine. The measured times exclude input generation.
Every checksum was checked. These are targeted microbenchmarks, not an overall
language speed ranking.

| Workload | Baseline median ms | Candidate median ms |
| --- | ---: | ---: |
| 40 finds in arithmetic run of 100,000 ints | 302.906 | 0.088 |
| 40 counts in repeated run of 100,000 ints | 371.614 | 0.071 |
| 40 absent finds in non-arithmetic vector of 100,000 ints | 289.381 | 2.835 |
| 40 reversals of 100,000-int arithmetic run | 22.036 | 0.078 |
| 1,000 pops from 100,000-int arithmetic run | 16.813 | 1.839 |
| clear a 100,000-int arithmetic run | 15.726 | 0.012 |
| 40,000 argument lookups with 1,000 CLI arguments | 186.917 | 35.814 |

Reproduce:
```sh
python3 tests/benchmarks/bench_compact_ops_263.py /path/to/baseline /path/to/candidate
```

Arithmetic runs are compact, so find/count/reverse and endpoint deletion
can avoid materialization. Narrow/wide vectors stay packed; mixed values
retain the original fallback. Indexed argv lookup only activates at 32 or
more arguments. Tiny timing values and cloud scheduling may vary substantially.

A separate six-workload general benchmark returned identical checksums
with both engines. In these local measurements, default VM total medians
were about 385 ms versus 392 ms (within observed timing variation), and Generic
VM totals were about 10.94 s versus 9.96 s (noisy; not a controlled claim of an
overall speedup). Generic function calls remain a bottleneck.

Validation of packed list behavior uses 3,027 assertions across
source, LMC1 and LMC2, three VM configurations, and enabled/disabled CLVS
(54,486 assertions), plus existing LMC and codeExtension tests.
