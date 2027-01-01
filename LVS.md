# Lumino 2.4.51 branch — full LumVM + unified LVS

This reference covers the full bytecode engine as of the 2.4.51 branch; the compiler optimizations documented below were introduced in 2.4.4 and 2.4.5. The version number 2.4.51 also denotes the VS Code extension build.

LVS is shared by the generic stack bytecode executor and the typed register executor. The parser creates an AST which is consumed by the compiler; no runtime evaluates syntax nodes. The typed optimizer specializes a detached recipe for eligible loops, otherwise the already-compiled generic LumVM executes the loop. Functions, methods, classes, native calls, collections, exceptions, selective modules and callbacks are compiled to generic instructions, with nested bytecode blocks for structured control flow. Functions retain compiled bodies and parameter defaults. Native functions are still C++ callbacks.

The generic VM uses LVS objects and scoped bindings; it is not yet a full register allocator and function calls use C++ stack frames. The typed VM additionally supports integer floor division, modulo, BAND, BOR and XOR. Both preserve arbitrary precision. No JIT, persistent bytecode files or garbage collector are added. Use --lvm-opcodes and --lvm-disassemble FILE.lmno. LUMINO_VM=0 disables only typed specialization, never bytecode execution. ABI v5 requires recompiling DLLs.

## 2.4.5 optimized LumVM

Compact 32-bit instruction operands, separate hot arithmetic handlers and fused integer loop back-edges. Typed list/dictionary instructions support integer lists and string-to-integer dictionaries with guarded specialization, preserving aliasing and error semantics. Other collections continue in generic LumVM. Simple return-expression functions use indexed parameters and avoid constructing a lexical scope or throwing a return signal. Generic empty loop scopes are elided conservatively; closures retain separate lexical scopes. No AST execution is reintroduced. `rescon.lvm_fast_calls()` counts indexed fast calls. Native object layout is unchanged (ABI v5); function bytecode remains opaque to native modules.

Pure integer return-expression functions with typed parameters can be inlined into a typed register loop. Standard initialized math module unary functions are compiled to native numeric opcodes; arbitrary DLL calls remain generic. No-argument functions with no captured local scope avoid redundant scope allocation. Simple attribute compound assignments avoid duplicate receiver lookup. All guards are checked at specialization time; unsupported calls continue in generic LumVM.

Counted loops with one simple arithmetic operation and a unit increment may use a checked tight native kernel selected from LumVM instructions. It preserves arbitrary-precision overflow by resuming at the exact opcode. It does not replace loops with precomputed results. `rescon.lvm_tight_loops()` counts completed invocations that entered this kernel.

## CLVS collection indexing (2.4.54)

The runtime adds an ordered hash index for dictionary keys and set members with scalar types (numeric, string, bool, VOID). The ordered vector remains the canonical representation, so insertion order, aliases and old syntax remain unchanged. Numeric hashes use the existing int/float comparison semantics and resolve collisions with full equality, choosing the earliest matching position. Scalar-only lookups and appends are expected amortized O(1), excluding key hash/equality cost; deletion, raw vector access, sorting and reversing may require an O(n) rebuild. Collections containing mutable or composite keys retain the original linear path. List/tuple membership scans no longer copy the vector. The typed LumVM accepts integer lists with int constraints and integer tuple reads; tuple writes still use the checked generic path. The old SDK base class layout and vtable are unchanged. Loading a native extension disables host indexing for the rest of the process because its raw mutable references may escape. Set `LUMINO_CLVS=0` to disable the hash index for comparisons. No speedup is claimed until native benchmarks run.

## Fixed-array tuples (2.4.55)

Tuples created by the runtime, including typed tuples, store their elements in a fixed-size `unique_ptr<V[]>` array, with a length, rather than in a resizable vector. The typed LumVM, indexing, length, comparison, truth, display, search and checked conversion use a non-owning sequence view. Rebinding creates or references a new tuple; the original stays alive as long as an alias exists. The array stores shared LVS references, including arbitrary-precision integers; this version does not introduce unboxed primitive arrays. The existing public SDK base classes and virtual `a()` method remain. Calling the legacy mutable-vector method explicitly materializes a vector once, releases the array, and thereafter uses the vector as canonical storage; direct access to concrete base-class data fields (rather than the virtual SDK methods) is not supported by this optimization. Runtime APIs which return a list of arguments or an iterable snapshot still copy references as required. No speedup is claimed before measuring.

## CLVS Compact and LCE (2.4.56)

- The LCE compiler emits an allocation-free integer call-stack program for pure integer functions (including guarded direct recursion, branches, and literal defaults). The lexical function binding is checked before recursive execution. Overflow, unsupported inputs, missing return, or depth limits return to the original BigInt-capable execution path. Pure default expressions depending on earlier integer parameters can also be inlined by typed LumVM. Impure or dynamic defaults retain the original call-time evaluation.
- Eligible integer loops use a native register bank and resume at the exact failed instruction on overflow or bounds errors. Nested loops and non-shadowing iteration-local integer/string declarations can share one plan.
- Scalar-only integer collections use compact primitive storage: resizable `vector<int64_t>` lists, fixed `int64_t[]` tuples, and ordered packed key/value pairs for dictionaries and sets. Dense nonnegative integer keys use an adaptive direct index; sparse/negative keys use an open-addressed hash table. Composite and non-small values use the legacy representation. Scalar hash collisions retain full equality checks. Raw SDK vector access materializes the canonical legacy data; host packed/hash paths are disabled after loading a native extension. Direct access to concrete base-class data fields is not a supported compatibility guarantee.
- The compact speculative loop engine uses 16-byte tagged scalars for small ints, booleans, VOID and interned strings, with shadow copies of scalar slots and fixed-size mixed-list cells. It commits only after successful execution; otherwise the original VM executes the unchanged program. It is not a global replacement for all `shared_ptr<Value>` objects. Float, BigInt, classes, complex object graphs, and general user calls use the appropriate existing paths.
- Strings can be compared, indexed by UTF-8 character, and transformed inside typed loops; homogeneous string lists are also eligible. The string pool belongs to the compact loop plan, not to the entire runtime.
- `LUMINO_VM=0` disables the new specialized loop/call engines; `LUMINO_CLVS=0` disables packed collection and hash paths. The old public `Value` virtual interface and TypeIDs are retained. The Linux native website integration and SDK materialization tests exercise the compatibility layer; existing third-party DLL binaries are not exhaustively certified.

## CLVS-ADT (2.5.0-rc2)

Direct dense int64 values, occupancy bitmap and insertion order, with adaptive sparse hash fallback and legacy boxed storage for mixed values. The initial dense capacity is 16. The typed LumVM supports fused integer and string-key updates with arbitrary-precision fallback. No Robin Hood implementation or global string interning is claimed. Native extensions must be rebuilt using the beta ABI.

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
operations use generic LumVM. Simple `for(item in source){target.append(item)}`
loops fuse when both lexical names resolve to built-in collections. They
snapshot before mutation (including aliases), preserve input/target type
checks, and check cancellation. Packed int collections transfer native
values directly and packed set construction shares immutable COW backing
without changing insertion order or isolation. Debug sessions keep generic
statement execution. No bytecode or SDK layout change is required.


## 2.6.0 — function-local register programs

Ordinary strict-syntax functions with a checked subset of local operations
now compile to a bounded, detached three-address program at function
definition time. Small integers, booleans and floats are held inline;
object values retain the normal LVS representation. Locals use numeric
slots and do not allocate Scope maps. Arbitrary precision and mixed
operations use the normal checked operators. The guarded call graph only
uses known local-register functions and the original set constructor,
with built-in collection methods and initialized math methods. Shadowed
or lazy names, unsupported constructs, native extensions, worker tasks,
and debugger sessions retain the existing LumVM. No result memoization.

Ordered-set-to-fresh-list copy chains fuse when the intermediate values
are unobservable; packed integer values remain native. Simple counted
accumulations and scans with an early scalar return execute each iteration
in a checked native kernel with exact overflow fallback. Read-only UTF-8
character membership counts fuse into a single pass, preserving the
normal grouping and membership rules. Local function calls can consume
arguments directly from the existing operand stack. These are general
code-shape optimizations, not functions selected by name.

`LUMINO_LVM_LOCAL=0` disables the new backend independently of other
optimizations. `rescon.lvm_local_calls()` and `rescon.lvm_local_ops()`
report executed local-register functions and instructions. Existing
`vm_loops` and `lvm_fast_calls` also include executed fast-frame loops
and calls. The public native value layout and SDK ABI are unchanged.

A counted loop consisting only of a direct guarded local-function call and
an assignment can hoist the call-graph guard and reuse its argument slots.
It still executes every call, refreshes the loop-index and destination
arguments when referenced, and checks every assignment. Bound/step
overflow, lazy bindings, dynamic targets and side-effecting unsupported
callees retain the earlier loop executor. The counter
`rescon.lvm_local_call_loops()` reports this fusion.

For acyclic local functions, nonescaping packed integer list temporaries
stay in frame-owned inline buffers and materialize an ordinary aliasable
list if an operation needs it. A guarded fresh-list length/sort/index
pipeline may run entirely in that native buffer; it still constructs the
ordered unique values and sorts them each call. Read-only literal-character
sets can be folded to their membership table, not a result of any scan.
The original built-in set identity is checked before any such fusion.

For invariant-argument call loops, a guarded native collection pipeline
may reuse scratch capacity (not values) across actual function executions.
An overwritten untyped list may reuse its storage only when both the
object and its packed backing are uniquely owned; any live alias forces
a fresh value. Captured-name rebinding, changing argument slots, raw SDK
access and unsupported call targets decline this batch path.
