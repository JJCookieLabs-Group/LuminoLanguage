# rescon — Resource Control (Lumino 2.5.6)

Resource monitoring only: no enforced time or memory budgets, no resource-block syntax, and no native DLL unloading. Commands such as `limit_memory` and `limit_time` are **not implemented**.

```lmno
addm //lumlan//
addm //rescon//
lumlan.init()
rescon.init()
lumlan.cprint(rescon.report())
```

Memory functions return bytes: `memory()` is resident working set, `memory_peak()` is peak resident working set, `memory_total()` and `memory_available()` are host RAM. `elapsed()` returns seconds since runtime creation; `cpu_time()` returns process CPU seconds; `cpu()` is average process CPU percentage since runtime creation (100% equals one logical core; can exceed 100%). `report()` returns these metrics as a dictionary. `modules()` returns a dictionary of known module names and logical states; `is_loaded(name)` and `is_initialized(name)` query those states, not physical DLL mapping.

This stage supports Windows and Linux. It is monitoring only: no memory/time caps, DLL unloading or resource blocks. Internal code remains linked into lumino.exe. These metrics are not a security sandbox. The `packages/int` directories contain metadata; external packages live in `packages/ext` and are not preinstalled.

## LumVM

`rescon.lvm_enabled()` is always TRUE. `rescon.vm_enabled()` is the historical typed-specialization flag. `rescon.vm_loops()` counts completed specialized loop executions. `rescon.lvm_generic_loops()` counts entered generic loops. `rescon.lvm_instructions()` counts dispatched generic instructions (not typed opcodes). Set LUMINO_VM=0 to force generic LumVM; there is no AST executor.

2.4.5: `rescon.lvm_fast_calls()` returns completed-entry count for indexed fast function calls. The typed loop count now includes eligible integer collection loops.

`rescon.lvm_tight_loops()` counts completed typed loop invocations using the checked tight arithmetic kernel, including those that resume normal LumVM after BigInt promotion.

## Cycle collection (2.5.6)

The native core automatically detects unreachable cycles of tracked lists, dictionaries, tuples, scopes, functions and instances. Reference counting still releases acyclic objects promptly. `rescon.gc_collect()` triggers a pass and returns the number of graph nodes collected. `rescon.gc_enabled()` checks availability. A third-party native extension disables collection because arbitrary DLL callbacks and threads cannot be safely traced; opaque built-in native captures are conservatively retained. RSS may remain high due to allocator caching, even after objects are collected.

`rescon.lvm_local_calls()` and `rescon.lvm_local_ops()` count local-register function calls and dispatched local instructions. `LUMINO_LVM_LOCAL=0` disables this function backend.

`rescon.lvm_local_call_loops()` counts fused counted call/assignment loops. Each called function still runs on every iteration.
