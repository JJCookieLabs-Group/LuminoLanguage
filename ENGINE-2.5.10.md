# Lumino 2.5.10 — Generic register execution

The generic LVM executes eligible arithmetic expressions using dynamic, tagged
temporaries. Small integer, floating-point and boolean results are materialized
only when necessary; loaded objects retain their original references. Overflow,
exact division, collections, and unsupported operations still use the universal
value implementation. This is not a typed-loop compilation or an algebraic
rewrite.

Small functions with read-only lexical captures and scope-free conditional
returns can use compact local frames. Direct named calls can pass their
arguments from the existing operand stack without allocating a separate vector.
Calls involving lazy name resolution, native extensions, local declarations,
or unsupported bytecode retain the ordinary execution path. The typed compiler
keeps its existing priority.

Diagnostics in rescon:
- lvm_register_execs(): executed register programs.
- lvm_register_calls(): calls using the compact generic function frame.
- lvm_register_ops(): numeric operations on dynamic register temporaries.
- lvm_fast_calls(): includes the new eligible register calls as well as the
  previous fast call paths.

Run a same-machine comparison (five interleaved samples per case):
```sh
python tests/benchmarks/execution2510.py build/lumino --baseline ../lumino-2.5.9/build/lumino
```
The script explicitly uses LUMINO_VM=0 to measure the generic executor.
