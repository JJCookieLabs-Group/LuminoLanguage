# Generic VM 2.6.1 development — Phase 1 candidate

The stable engine is unchanged. The development base is `7dc90f9f958b7816bdd6aab6358401acb2df8bc7` (2.6.0 with module CLI and LPM 0.3).

## Implementation

Retain the existing `V`/LVS ownership and ABI9 representation. The pre-existing `RegisterValue` scalar expression path already stores new integer/float/bool results without boxing. The first targeted change extends that optimization through assignment and eligible compound assignment: when the destination owns its scalar box uniquely, retain it and write the new value directly. Loaded/aliased values, external native modules, unsupported types, checked conversions, exact division and overflow continue through the existing boxed path. No new public primitive representation, unsafe raw pointer ownership or ABI change is introduced.

Two broader experiments (using RegisterValue for every operand stack, and changing the four-instruction generic interpreter path) were rejected: they incurred unacceptable regressions on some mixed/duel workloads. The candidate here deliberately changes only the existing scalar register executor. The Generic VM continues to execute the whole bytecode language and is not forced through typed/local loop compilation.

## Local verification and targeted results

- 253 runtime-contract invocations passed, 201 extreme cases passed, 1,122 independent assertions, and 720 differential assertions in all four existing modes passed. New `generic_phase1_values.lmno` tests passed in Generic, Typed and Optimized modes.
- 22 microbenchmarks, 5 interleaved repetitions per variant/mode. Generic median for integer recurrence: 21.683 → 15.249 ms; dynamic `any` recurrence: 20.978 → 16.667 ms; float recurrence: 37.730 → 27.568 ms. Other cases were mixed; these are targeted gains, not a general speedup claim.
- Separate Linux allocation-event diagnostic (includes setup and verification, not peak memory): integer and dynamic recurrence 102,115 → 2,117 each, float recurrence 102,157 → 2,159. Source scope declarations, classes, Unicode and collection iteration remain future phases.

Full paired benchmark, full CTest and cross-platform validation are required before accepting this candidate as the completed first phase. `tests/benchmarks/compare_generic261.py` compares equal work across all three VM switches, records min/median/max and raw output, and asserts all results. The `generic261-perf.yml` workflow runs it with the fixed base commit. No release or installer is published by this workflow.

## Final cross-platform validation

[GitHub Actions 51903315213](https://github.com/JJCookieLabs-Group/LuminoLanguage/actions/runs/51903315213): both OS passed 118 CTests and every benchmark assertion. Five paired measurements, median in ms:

| OS | Generic baseline → candidate | Typed baseline → candidate | Optimized baseline → candidate |
|---|---:|---:|---:|
| Windows | 26973.63 → 26986.97 | 19716.16 → 19744.54 | 130.39 → 127.14 |
| Linux | 10683.88 → 10699.51 | 5542.86 → 5530.46 | 115.37 → 119.14 |

Generic integer recurrence: Windows 37.179 → 27.007 ms, Linux 27.352 → 18.521 ms. Targeted improvement confirmed; full duel roughly neutral. Native Windows and LPM routing checks passed.
