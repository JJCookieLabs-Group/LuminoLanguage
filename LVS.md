# Lumino 2.4.51 branch — full LVM + unified LVS

This reference covers the full bytecode engine as of the 2.4.51 branch; the compiler optimizations documented below were introduced in 2.4.4 and 2.4.5. The version number 2.4.51 also denotes the VS Code extension build.

LVS is shared by the generic stack bytecode executor and the typed register executor. The parser creates an AST which is consumed by the compiler; no runtime evaluates syntax nodes. The typed optimizer specializes a detached recipe for eligible loops, otherwise the already-compiled generic LVM executes the loop. Functions, methods, classes, native calls, collections, exceptions, selective modules and callbacks are compiled to generic instructions, with nested bytecode blocks for structured control flow. Functions retain compiled bodies and parameter defaults. Native functions are still C++ callbacks.

The generic VM uses LVS objects and scoped bindings; it is not yet a full register allocator and function calls use C++ stack frames. The typed VM additionally supports integer floor division, modulo, BAND, BOR and XOR. Both preserve arbitrary precision. No JIT, persistent bytecode files or garbage collector are added. Use --lvm-opcodes and --lvm-disassemble FILE.lmno. LUMINO_VM=0 disables only typed specialization, never bytecode execution. ABI v5 requires recompiling DLLs.

## 2.4.5 optimized LVM

Compact 32-bit instruction operands, separate hot arithmetic handlers and fused integer loop back-edges. Typed list/dictionary instructions support integer lists and string-to-integer dictionaries with guarded specialization, preserving aliasing and error semantics. Other collections continue in generic LVM. Simple return-expression functions use indexed parameters and avoid constructing a lexical scope or throwing a return signal. Generic empty loop scopes are elided conservatively; closures retain separate lexical scopes. No AST execution is reintroduced. `rescon.lvm_fast_calls()` counts indexed fast calls. Native object layout is unchanged (ABI v5); function bytecode remains opaque to native modules.

Pure integer return-expression functions with typed parameters can be inlined into a typed register loop. Standard initialized math module unary functions are compiled to native numeric opcodes; arbitrary DLL calls remain generic. No-argument functions with no captured local scope avoid redundant scope allocation. Simple attribute compound assignments avoid duplicate receiver lookup. All guards are checked at specialization time; unsupported calls continue in generic LVM.

Counted loops with one simple arithmetic operation and a unit increment may use a checked tight native kernel selected from LVM instructions. It preserves arbitrary-precision overflow by resuming at the exact opcode. It does not replace loops with precomputed results. `rescon.lvm_tight_loops()` counts completed invocations that entered this kernel.

## CLVS collection indexing (2.4.54)

The runtime adds an ordered hash index for dictionary keys and set members with scalar types (numeric, string, bool, VOID). The ordered vector remains the canonical representation, so insertion order, aliases and old syntax remain unchanged. Numeric hashes use the existing int/float comparison semantics and resolve collisions with full equality, choosing the earliest matching position. Scalar-only lookups and appends are expected amortized O(1), excluding key hash/equality cost; deletion, raw vector access, sorting and reversing may require an O(n) rebuild. Collections containing mutable or composite keys retain the original linear path. List/tuple membership scans no longer copy the vector. The typed LVM accepts integer lists with int constraints and integer tuple reads; tuple writes still use the checked generic path. The old SDK base class layout and vtable are unchanged. Loading a native extension disables host indexing for the rest of the process because its raw mutable references may escape. Set `LUMINO_CLVS=0` to disable the hash index for comparisons. No speedup is claimed until native benchmarks run.

## Fixed-array tuples (2.4.55)

Tuples created by the runtime, including typed tuples, store their elements in a fixed-size `unique_ptr<V[]>` array, with a length, rather than in a resizable vector. The typed LVM, indexing, length, comparison, truth, display, search and checked conversion use a non-owning sequence view. Rebinding creates or references a new tuple; the original stays alive as long as an alias exists. The array stores shared LVS references, including arbitrary-precision integers; this version does not introduce unboxed primitive arrays. The existing public SDK base classes and virtual `a()` method remain. Calling the legacy mutable-vector method explicitly materializes a vector once, releases the array, and thereafter uses the vector as canonical storage; direct access to concrete base-class data fields (rather than the virtual SDK methods) is not supported by this optimization. Runtime APIs which return a list of arguments or an iterable snapshot still copy references as required. No speedup is claimed before measuring.

## CLVS Compact and LCE (2.4.56)

- The LCE compiler emits an allocation-free integer call-stack program for pure integer functions (including guarded direct recursion, branches, and literal defaults). The lexical function binding is checked before recursive execution. Overflow, unsupported inputs, missing return, or depth limits return to the original BigInt-capable execution path. Pure default expressions depending on earlier integer parameters can also be inlined by typed LVM. Impure or dynamic defaults retain the original call-time evaluation.
- Eligible integer loops use a native register bank and resume at the exact failed instruction on overflow or bounds errors. Nested loops and non-shadowing iteration-local integer/string declarations can share one plan.
- Scalar-only integer collections use compact primitive storage: resizable `vector<int64_t>` lists, fixed `int64_t[]` tuples, and ordered packed key/value pairs for dictionaries and sets. Dense nonnegative integer keys use an adaptive direct index; sparse/negative keys use an open-addressed hash table. Composite and non-small values use the legacy representation. Scalar hash collisions retain full equality checks. Raw SDK vector access materializes the canonical legacy data; host packed/hash paths are disabled after loading a native extension. Direct access to concrete base-class data fields is not a supported compatibility guarantee.
- The compact speculative loop engine uses 16-byte tagged scalars for small ints, booleans, VOID and interned strings, with shadow copies of scalar slots and fixed-size mixed-list cells. It commits only after successful execution; otherwise the original VM executes the unchanged program. It is not a global replacement for all `shared_ptr<Value>` objects. Float, BigInt, classes, complex object graphs, and general user calls use the appropriate existing paths.
- Strings can be compared, indexed by UTF-8 character, and transformed inside typed loops; homogeneous string lists are also eligible. The string pool belongs to the compact loop plan, not to the entire runtime.
- `LUMINO_VM=0` disables the new specialized loop/call engines; `LUMINO_CLVS=0` disables packed collection and hash paths. The old public `Value` virtual interface and TypeIDs are retained. The Linux native website integration and SDK materialization tests exercise the compatibility layer; existing third-party DLL binaries are not exhaustively certified.

## CLVS-ADT (2.5.0-rc2)

Direct dense int64 values, occupancy bitmap and insertion order, with adaptive sparse hash fallback and legacy boxed storage for mixed values. The initial dense capacity is 16. The typed LVM supports fused integer and string-key updates with arbitrary-precision fallback. No Robin Hood implementation or global string interning is claimed. Native extensions must be rebuilt using the beta ABI.

## 2.5.12 compact integer buffers

Packed lists and tuples encode exact arithmetic runs (and repeated values) as start, step and length. Irregular values use signed 32-bit elements when representable, promote to signed 64-bit elements as needed, and retain arbitrary-precision fallback. Shallow copies and iteration snapshots share buffers until mutation; ordinary aliases still refer to the same collection object. The private native C++ ABI is revised: rebuild native modules against the matching SDK.

## 2.6.0 — generalized register loops

Integer loop initializers may be computed expressions, not only literals. A
typed loop can return a scalar (integer, bool, string, float, or VOID) early;
completed writes are flushed and the surrounding function's return contract
and exception/finally handling still apply. The checked strided accumulation
kernel supports signed steps and inclusive bounds with exact BigInt fallback
on overflow, without folding a benchmark loop into a formula.

Homogeneous sequence iteration may infer integer/string registers from an
`any` element, including ordered set snapshots. Read-only char iteration
over strings and string membership in a set/string can run in registers.
Read-only typed char locals remain guarded; unsupported or mixed value
operations use generic LVM. Simple `for(item in source){target.append(item)}`
loops fuse when both lexical names resolve to built-in collections. They
snapshot before mutation (including aliases), preserve input/target type
checks, and check cancellation. Packed int collections transfer native
values directly and packed set construction shares immutable COW backing
without changing insertion order or isolation. Debug sessions keep generic
statement execution. No bytecode or SDK layout change is required.
