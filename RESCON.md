# rescon — Resource Control (2.4-dev1)

```lmno
addm //lumlan//
addm //rescon//
lumlan.init()
rescon.init()
lumlan.cprint(rescon.report())
```

Memory functions return bytes: `memory()` is resident working set, `memory_peak()` is peak resident working set, `memory_total()` and `memory_available()` are host RAM. `elapsed()` returns seconds since runtime creation; `cpu_time()` returns process CPU seconds; `cpu()` is average process CPU percentage since runtime creation (100% equals one logical core; can exceed 100%). `report()` returns these metrics as a dictionary. `modules()` returns a dictionary of known module names and logical states; `is_loaded(name)` and `is_initialized(name)` query those states, not physical DLL mapping.

This stage supports Windows and Linux. It is monitoring only: no memory/time caps, garbage collector, DLL unloading or resource blocks. Internal code remains linked into lumino.exe. These metrics are not a security sandbox. The `packages/int` directories contain metadata; external packages live in `packages/ext` and are not preinstalled.

## Experimental VM

`rescon.vm_enabled()` indicates whether pure integer loop acceleration is enabled. `rescon.vm_loops()` counts completed accelerated loop invocations (not iterations). All process memory measurements include VM register and bytecode allocations. Set environment variable `LUMINO_VM=0` to compare with the original AST interpreter. This preview does not implement resource budgets.

LVS preview also accelerates eligible typed string operations. All register banks are included in existing process memory metrics; see LVS.md. The VM remains optional with LUMINO_VM=0.

2.4.3 uses unified LVS in both engines; LVM additionally supports eligible floating point, boolean, conditional and more string operations. Process memory metrics include both engines. See LVS.md.
