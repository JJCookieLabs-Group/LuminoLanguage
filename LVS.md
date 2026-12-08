# Lumino 2.4.51 branch — full LVM + unified LVS

This reference covers the full bytecode engine as of the 2.4.51 branch; the compiler optimizations documented below were introduced in 2.4.4 and 2.4.5. The version number 2.4.51 also denotes the VS Code extension build.

LVS is shared by the generic stack bytecode executor and the typed register executor. The parser creates an AST which is consumed by the compiler; no runtime evaluates syntax nodes. The typed optimizer specializes a detached recipe for eligible loops, otherwise the already-compiled generic LVM executes the loop. Functions, methods, classes, native calls, collections, exceptions, selective modules and callbacks are compiled to generic instructions, with nested bytecode blocks for structured control flow. Functions retain compiled bodies and parameter defaults. Native functions are still C++ callbacks.

The generic VM uses LVS objects and scoped bindings; it is not yet a full register allocator and function calls use C++ stack frames. The typed VM additionally supports integer floor division, modulo, BAND, BOR and XOR. Both preserve arbitrary precision. No JIT, persistent bytecode files or garbage collector are added. Use --lvm-opcodes and --lvm-disassemble FILE.lmno. LUMINO_VM=0 disables only typed specialization, never bytecode execution. ABI v5 requires recompiling DLLs.

## 2.4.5 optimized LVM

Compact 32-bit instruction operands, separate hot arithmetic handlers and fused integer loop back-edges. Typed list/dictionary instructions support integer lists and string-to-integer dictionaries with guarded specialization, preserving aliasing and error semantics. Other collections continue in generic LVM. Simple return-expression functions use indexed parameters and avoid constructing a lexical scope or throwing a return signal. Generic empty loop scopes are elided conservatively; closures retain separate lexical scopes. No AST execution is reintroduced. `rescon.lvm_fast_calls()` counts indexed fast calls. Native object layout is unchanged (ABI v5); function bytecode remains opaque to native modules.

Pure integer return-expression functions with typed parameters can be inlined into a typed register loop. Standard initialized math module unary functions are compiled to native numeric opcodes; arbitrary DLL calls remain generic. No-argument functions with no captured local scope avoid redundant scope allocation. Simple attribute compound assignments avoid duplicate receiver lookup. All guards are checked at specialization time; unsupported calls continue in generic LVM.

Counted loops with one simple arithmetic operation and a unit increment may use a checked tight native kernel selected from LVM instructions. It preserves arbitrary-precision overflow by resuming at the exact opcode. It does not replace loops with precomputed results. `rescon.lvm_tight_loops()` counts completed invocations that entered this kernel.
