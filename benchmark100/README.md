# Classical 100 language-target benchmark

This experiment targets 100 named languages/dialects, with Generic and Optimized Lumino 2.6.1 counted as two VM configurations of one language. The report distinguishes successful measurements, unavailable tools and errors. It never substitutes another interpreter for an unavailable language or counts an unverified timing.

All implementations read a dynamic integer N, initialize x=1 and s=0, repeat N times:
```
x = (3*x + 1) % 9973
s = (s + x) % 1000003
```
and print s. No closed formula is substituted. Python provides an independently calculated checksum for small controls and 0, 100,000, 1,000,000 iterations. All timings are medians of 3 cold processes with compilation excluded. The zero-work measurement indicates startup overhead; large minus zero is an estimate, not a pure VM execution timer. All measurements use one CPU affinity on the same runner, so the launch-to-exit ranking is comparable only for this workload and runner. A dialect is explicitly labeled. We do not rank a language if any result check fails, a timeout occurs, or its toolchain cannot be installed. The current workflow uses trusted distribution packages and installed runner toolchains; further toolchains may need separate setup. It pins the exact frozen Lumino experimental engine, without modifying release branches.

## Third (final) coverage attempt

After 63 and then 76 validated distinct language/dialect targets, retain all original 100 and try 15 supplemental genuine targets (including explicitly labeled dialects and domain-specific languages). This increases the chance of getting close to 100 verified results, rather than fabricating timings for absent runtimes. All 115 targets use the same workload, same output oracle, same runner and ranking rules. Lumino contributes two VM configurations, but one language. The report lists each candidate and its actual status.
