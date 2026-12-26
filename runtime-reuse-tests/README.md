# Worker Runtime reuse

A pool thread retains its own Runtime shell. Each task receives fresh root and module scopes, independent snapshots/results, new resource timing counters, zero execution counters, fresh RNG entropy, and a reset task identity and garbage collector. Only audited builtin and Math/Console/time/random native function templates are cached; fresh scalar values are created from the Math templates. Package extensions and rescon/multitasks callbacks are constructed for each task. Task data, scopes, module state, native DLL references, errors and previous RNG state are not retained. The bounded cache is thread-local and disappears at pool teardown.

Set `LUMINO_MULTITASKS_RUNTIME_REUSE=0` to construct a fresh Runtime per task (same thread pool). This diagnostic setting lets benchmark comparisons isolate Runtime reuse from thread creation.

Running with `LUMINO_MULTITASKS_POOL_SIZE=1`, test `runtime-reuse-tests/isolation.lmno` with both `LUMINO_VM=0` and `LUMINO_VM=1`, and both reuse settings. Compare throughput with `python3 runtime-reuse-tests/compare.py /path/to/lumino result-directory`; the benchmark measures 7 paired repetitions in both VM modes with one pool thread.
