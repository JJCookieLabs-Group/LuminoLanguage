# Lumino Value System (LVS) — preview 1

LVS is an internal C++17 representation for the register VM. Each bank has a known type, so values do not need a string type tag or a universal Val allocation. SmallInt stores int64_t directly, BigInt is allocated only on overflow and released on demotion, and StringValue stores std::string directly. Float and Bool structures are defined but not executed by the VM yet.

The compiler resolves eligible typed integer and string variables once per loop invocation. String opcodes cover copy, concatenation, trim/strip, lstrip, rstrip, upper, lower, capitalize and swapcase. Chained calls and loop-local temporaries reuse storage. Explicit .smanip methods require an initialized module; legacy direct methods retain their original semantics. Unicode case conversion is still ASCII-only, and trim uses the existing whitespace rules. Unsupported operations, functions, collection types and dynamic bindings use the AST interpreter.

The VM writes back changed external variables at loop exit. Existing Val objects are not mutated in place. The VM's registers and temporaries are included in process-wide rescon memory metrics. rescon.vm_loops counts completed eligible loop invocations, not iterations. Set LUMINO_VM=0 for AST parity or benchmarking.

This is not a public ABI change: native extensions, the AST and public Val layout stay unchanged. Float/bool execution, collections and full AST migration are future work. No memory caps or JIT are implemented.
