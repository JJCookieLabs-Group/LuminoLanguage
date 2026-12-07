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
