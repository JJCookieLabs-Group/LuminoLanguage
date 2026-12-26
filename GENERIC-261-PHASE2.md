# Generic VM 2.6.1 development — Phase 2 candidate

Phase 1 cross-platform validation completed successfully (run 51903315213). Phase 2 builds on phase 1 commit `51b66ad135eb4c42b3c52b342077d59e5f3d0d47`. Stable main and installers remain untouched.

## Implementation

A conservative allowlist identifies **flat** lexical loop bodies with initialized scalar declarations and no calls, closures, imports, nested blocks, global or temporary declarations. Generic execution uses a private frame executor retaining existing register operations and recycled `Scope` map nodes. Nodes are detached after every iteration, so initialization and shadowing always see the appropriate outer binding. The previous box is retained only for unique scalar values; escaped references and non-scalars are released. Exception, return and loop-control handling preserve the existing semantics. Debugger and external native paths remain conservative. ABI9 and all public object layouts remain unchanged. Other loop bodies use the old path.

Cold/noinline entry wrappers isolate the uncommon new dispatch from existing hot paths. Early prototypes that extended the general register dispatcher showed unrelated regressions and were rejected. No closed-form or skipped work is used here.

## Local phase 2 verification

253 runtime contracts, 201 extreme cases/1,122 assertions, 720 independent differential assertions across four modes, six focused phase 1 and phase 2 tests across three modes. All passed. 22 microcases, 5 paired repetitions per mode, exact result assertions. Full six-function duel 5 paired repetitions, identical results. Same cloud CPU and C++23 toolchain.

| Mode | Phase 1 median (min–max), ms | Phase 2 median (min–max), ms |
|---|---:|---:|
| generic | 9484.69 (8922.76–10706.15) | 9088.17 (9042.14–9770.25) |
| typed | 4513.96 (4203.18–4696.58) | 4567.26 (4124.52–4812.60) |
| optimized | 105.10 (102.70–217.63) | 121.97 (105.07–133.59) |

The initial optimized five samples were noisy, so an additional 25 randomized paired repetitions were executed on a pinned CPU: phase 1 median **106.81 ms** (92.59–127.56), phase 2 **102.78 ms** (90.88–118.65). No consistent regression in optimized duel in this follow-up. Cross-platform paired CI still required.

## Scope declaration target

- `scope_decl`: 54.341 → 29.828 ms (5 paired samples).
- `nested_function`: 228.905 → 212.700 ms (5 paired samples).
- `int_recurrence`: 16.250 → 16.488 ms (5 paired samples).
- `any_recurrence`: 16.049 → 16.497 ms (5 paired samples).
- `class_method`: 32.012 → 31.901 ms (5 paired samples).
- `mixed_any`: 131.921 → 135.064 ms (5 paired samples).
- `unicode_scan`: 5.609 → 5.444 ms (5 paired samples).

Separate glibc allocation-event measurement for 100,000 loop-local declarations: **302,934 → 2,111** (−99.3%). Counts include setup and assertions, not peak memory. Scope and map-node recycling is bounded by the statically checked body.

Next: function calls and frames with guarded fallback; do not infer general speedup from one loop. Explicit performance validation before phase acceptance.

## Cross-platform results

[GitHub Actions 51905072835](https://github.com/JJCookieLabs-Group/LuminoLanguage/actions/runs/51905072835): 121/121 CTests passed on both platforms. Scope declarations: Windows 79.940 → 31.423 ms; Linux 65.680 → 37.318 ms. Full duel paired medians:

| OS | Generic | Typed | Optimized |
|---|---:|---:|---:|
| Windows | 26477.50 → 26423.81 | 19940.59 → 19704.10 | 122.68 → 124.13 |
| Linux | 10738.41 → 11436.49 | 5540.27 → 6154.69 | 118.59 → 119.53 |

Scope improvement confirmed. The Linux broad duel has a 6.5% Generic and 11.1% Typed regression despite targeted gains; no stable release is authorized. Phase 3 must measure cumulative performance directly against phase 1 and eliminate or account for that regression before acceptance.
