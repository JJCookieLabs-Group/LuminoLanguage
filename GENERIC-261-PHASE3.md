# Generic VM 2.6.1 development — Phase 3 candidate

Phase 2 commit `f53143dc5a1743b7aaf304ae2882ac326835950b` passed 121/121 CTests per OS and improved flat declaration scopes. The Linux paired duel regressed, so this phase includes cumulative CI against phase 1. Stable engine and installers remain untouched.

## Implementation

- Bounded per-Runtime cache of empty ordinary-function scopes and detached map nodes. Recycle only when actual shared ownership is unique after the call; escaping closures and other owners preserve their original Scope. Node values are cleared, not retained as object roots. Worker reset clears the cache. External native modules and debugger use the original path.
- Ordinary Generic named calls with straightforward operands use the existing operand range and validated argument binding, avoiding an extra heap vector. Fast/virtual/native dispatch, recursion depth, cancellation, defaults, errors, and closure semantics retain their established rules.
- Generic direct scalar call + assignment retains eligible return results inline through existing `RegisterValue` and unique destination storage. Eligibility is determined at bytecode compilation, and captured lexical reads/return contracts are checked. Conditional, virtual, boxed, and non-scalar paths retain fallback. No benchmark-specific logic or public SDK/ABI9 layout change.

## Local verification and performance

All 253 runtime contract cases, 201 extreme cases (1,122 independent assertions), 720 independent differential assertions across four modes, focused call/closure/frame tests all modes, and six exact call-store diagnostic cases pass. Both equivalent development source and the actual nominal source/header layout were checked.

| Mode | Phase 2 median (min–max), ms | Phase 3 median (min–max), ms |
|---|---:|---:|
| generic | 9410.14 (9043.70–11296.01) | 8628.24 (7931.89–10643.96) |
| typed | 4315.99 (4109.72–5137.18) | 3757.22 (3169.87–4803.32) |
| optimized | 103.69 (92.36–114.20) | 96.39 (92.67–161.03) |

Five paired measurements on one pinned cloud CPU, same configuration. All outputs verified. Generic duel about 8.3% lower; candidate still far from long-term goal. Nominal-source focused repeat: function_call median 50.019 → 37.953 ms; nested_function 223.935 → 173.033; scope_decl 31.550 → 32.495. Separate allocation probe function_call 102,227 → 2,228 (−97.8%), nested_function 332,809 → 212,574 (−36.1%).

| Microcase | Generic phase 2 (ms) | Generic phase 3 (ms) |
|---|---:|---:|
| `function_call` | 45.210 | 37.951 |
| `nested_function` | 226.092 | 183.956 |
| `scope_decl` | 40.606 | 35.970 |
| `class_method` | 34.747 | 28.347 |
| `mixed_any` | 138.807 | 145.691 |
| `unicode_scan` | 6.148 | 5.488 |

The CI compares directly against the verified **phase 1** commit to check cumulative effects of scopes and calls, especially the prior Linux duel regression. Phase-local timings above are compared to phase 2. Do not publish 2.6.1 before full validation.
