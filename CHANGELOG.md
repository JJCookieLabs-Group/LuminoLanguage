## 2.6.3

- LMC2 compact, source-free bytecode with checked LMC1 compatibility, CLI compilation, verification and disassembly.
- Native internal packages are linked through verified LMC2 modules; built-in primitives and native extension ABI remain unchanged.
- `codeExtension` provides process arguments and context; `pkgExtension` remains an alias. Large argument sets use indexed membership.
- Compact integer lists and tuples support native find/count; compact lists reverse, clear, pop and delete without unnecessary materialization. Copy-on-write and mixed-type fallback are preserved.
- Shorter LMC decode/encode and typed-plan reconstruction paths.
- Publication is gated on Windows/Linux runtime, LMC, LPM, installer and VSIX validation.

## 2.6.2 — Stable (2026-12-26)

- Integrate systcm (64 public names): owned process execution and asynchronous jobs, bounded native memory handles, typed integer/float access, OS-backed randomness, atomic writes and advisory file locks.
- Introduce compact contiguous byte storage for native producers, slicing, equality, copying, file I/O, encoding and multitasks transfer; legacy SDK access can materialize values on demand.
- Fix process-group cleanup, truncated UTF-8 capture, child working-directory executable resolution and filesystem traversal through symbolic links.
- Include the experimental 2.6.1 Typed VM improvements and existing LPM version-aware package routing.
- Engine validation: Windows and Linux runtime tests, LPM routing, VS Code extension tests and three VM configurations passed on commit 7acafe739ed8aed7c7ded4bdec617d6d4e97d5d1.
- Linux CI binary requires glibc 2.43; use a source build on older distributions. The VSIX is independent of the runtime. Stable downloads include SHA-256 manifests (not Authenticode signatures).
- Preserve 2.6.0 and older branches; new development starts from the stable 2.6.2 snapshot.

## 2.6.0 — Stable

- Adopt the validated local-register LVM, native loops and packed collection optimizations, with generic fallback preserving semantics.
- Correct collection/math/time/random argument contracts; exact floating-point sum, exponent range and ULP edge cases; runtime statement-line diagnostics.
- Version-aware LPM 0.3.0 with per-package variants, semantic compatibility ranges and legacy registry support (see LPR_ROUTING.md).
- Stable, lightweight VS Code extension (syntax, completion, run button, debugger) using an independent runtime. Native C++23 WebAssembly Playground.
- Keep 2.5.0 and older branches available for migration.

### Development history

- Add a native, stdio-based interactive debugger for the main source: verified breakpoints, variables, stepping and call frames; normal execution remains unchanged.
- Select controlled/uncontrolled typed loop kernels once, avoiding cancellation-check overhead in ordinary main-thread loops.

- Cooperative worker cancellation and wall-time deadlines (including queue time), without forcible thread termination.
- Optional per-worker managed-memory estimate and budget, not an OS RAM cap.
- Reuse the isolated worker Runtime shell and audited immutable native function templates. Fresh task bindings, resource counters, RNG and GC each invocation.

- Lazily reuse native worker threads in a bounded pool; add isolated bounded FIFO channels with finite waits.
- Share immutable backing for eligible portable values, preserving independent interpreter wrappers and detaching on mutation.
- Count UTF-8 characters in word-sized batches and preserve cached lengths across typed string concatenation.
- Report native syntax token coordinates and expose Unicode-aware VS Code diagnostics, suggestions and quick fixes.
- Rebuild native extensions with private SDK ABI revision 9; older native binaries are rejected.


- Bound package namespaces, separate function and method definitions, explicit super dispatch, reserved identifiers, Unicode selective imports, function-reference callbacks.

- Module-qualified package methods with exact Unicode names; legacy quoted member syntax disabled by default.

- Native function and class declarations, direct calls and `dynamique`.
- `pkgExtension` for extension methods; `Console` for terminal I/O and ASCII logo.
- Opt-in 2.5 migration mode; native and generic syntax tests.
- Maintains alpha1 multitasks; updates VS Code grammar source.

## 2.6.0-alpha1 — Native multitasks

- Introduce the internal multitasks module and isolated native threads with root function snapshots, start/join, result and error transport, status, cancellation before start and release.
- Keep mutable values, code execution caches and garbage collection isolated. Restrict native DLLs and unsupported modules in workers. No shared-memory synchronization or running cancellation in alpha1.
- Retain 2.5.13 engine optimizations. Add Linux/Windows regression tests and an overlap/CPU parity benchmark. See docs/packages/MULTITASKS.md.

## 2.5.13 — Compact string indexing

- Store UTF-8 group widths using two bits per character and a byte checkpoint every 64 groups. ASCII and single-byte strings retain direct indexing without an allocated index.
- Share the algorithm between typed LVM string registers and generic indexing, length and slicing. Weak caches never retain the source string; DLL-loaded runtimes bypass the generic cache.
- Preserve legacy malformed-byte grouping, including groups wider than four bytes, through a fallback offset table. No change to native Value layout or private ABI revision.
- Include C++ randomized parity tests, Lumino regression tests in both execution modes and an exact-version Linux comparison workflow.

## 2.5.12 — Compact memory

- Pack signed 32-bit integers in lists and tuples when possible, transparently widening to 64 bits as necessary; arbitrary-precision integers remain supported.
- Compress exact arithmetic runs and repeated values without allocation proportional to their length; materialize irregular mutations into packed vectors.
- Share packed buffers for snapshots and shallow copies, detaching before mutation.
- Defer OpenSSL loading on Linux until native module integrity verification is needed. Verification remains mandatory.
- Release the top-level AST after compilation and enable optional size-conscious release compilation with GCC O2/LTO on Linux (`LUMINO_COMPACT_BUILD`).
- Native SDK private ABI revision 7: rebuild third-party native modules for this runtime.
- Add a same-runner RSS/PSS/peak and performance comparison with 2.5.11. Benchmark both arithmetic runs and irregular values; the <5 MiB RSS target is measured rather than assumed.

## 2.5.11 — String execution

- Typed LVM now formats integer, floating-point, boolean and string interpolations in reusable registers, while preserving generic fallback for unsupported expressions.
- Format integers with `to_chars` and keep arbitrary-precision integer formatting unchanged.
- Generic register formatting and unaliased string compound append avoid unnecessary allocations; shared values and native plugin behavior are preserved.
- Cache UTF-8 character counts separately from index positions; len() does not allocate an index table.
- Add same-machine 2.5.10 baseline comparisons and UTF-8, alias, overflow and side-effect tests.

## 2.5.0 — Stable (2026-12-15)

- Promote RC5 HPE without changing its execution algorithms: RC3 typed VM, RC4 dense integer dictionaries, compact call kernels, ALF, QMA, grouped module imports and initialization.
- Public runtime and VS Code version 2.5.0; retain the RC5 private ABI identifier (matching compiler and dependencies required).
- Windows workflow rebuilds, runs regression tests and packages a version-matched VSIX and runtime.
- Keep 2.4.56 and all release-candidate branches in the repository history.
- LPM remains 0.2.0-dev1; native packages are not universally binary compatible. The browser runtime and Marketplace are separately released.

## 2.5.0-rc5 — Conservative HPE integration

- Restore the RC3 typed LVM exactly, removing the RC4 MulAddHint and dictionary-accumulator instruction fusions.
- Retain RC4 implicit consecutive-key storage, multi-module imports, initialization, aliases, and all regression tests.
- Keep the RC3 HPE call selector; its fused execution path is the same as RC2.
- Rebuild native extensions with the matching RC5 SDK. Performance must be measured again on Windows.

## 2.5.0-rc4 — Multi-module syntax

- `addm //m1, m2, m3//` with optional named aliases.
- `#[m1, m2, m3]#.init()` with sequential initialization.
- Parser validation, completion, highlighting, and regression tests.

## 2.5.0-rc4 — HPE dense dictionary and integer fusion

- Implicit consecutive integer keys; allocate order/occupancy only on transition to a nonconsecutive dictionary.
- Fuse adjacent integer multiplication/addition and dictionary update/accumulation with exact overflow fallback.
- Keep RC3 HPE kernels, language and filemgr diagnostics. Rebuild native extensions.

## 2.5.0-rc3 — experimental HPE

- Integrate the original compact LCE and RC2 fused LCE in one engine.
- Select by eligible instruction shape; retain diagnostic legacy/fused modes.
- Add filemgr timeout diagnostics and six HPE parity tests.
- Native private ABI changes; rebuild native extensions.

## 2.5.0-rc2 — register and branch improvements

- Fuse checked integer backedges with their less-than condition.
- Reuse fresh integer expression registers for local declarations.
- Evaluate invariant string comparisons once per typed plan.
- Sync changed public integer bindings on exit or fallback instead of marking every register write.
- Fuse LCE local comparisons and branches.
- Accelerate sequential dense dictionary/set insertion.
- Preserve RC1 and R2 functionality; private ABI rc2 requires rebuilding native plugins.

## 2.5.0-rc1 — performance and release candidate

- Fuse local integer arithmetic/comparisons with constant operands in the compact call engine, preserving BigInt fallback and recursion guards.
- Compile short-circuit AND conditions directly to false branches in the typed VM.
- Specialize modulo by a literal positive power of two as an exact bit mask.
- Write eligible pure integer expression results directly into their destination register.
- Fuse packed-list read/add/write and reuse an immediate read of the updated cell, with exact generic fallback.
- Sort packed integer lists directly; stable boxed fallback for other lists and sets.
- Resolve QMA module/instance members with one map lookup, without a persistent cache.
- Preserve beta2-R2 codecs, ALF, CLVS-ADT, QMA, filemgr isolation and C++23. Native SDK ABI label changes: rebuild native modules.

## 2.5.0-beta2 — performance and parity

- Exact widened sum for monotone additive/subtractive counted loops, with original overflow fallback.
- Guarded reciprocal division for nonnegative int64 operands, preserving signed floor semantics and mutable divisors.
- Split small-register arithmetic dispatch and skip occupancy bitmap reads for consecutive dense keys.
- Retain QMA, CLVS-ADT, UTF-8 and Base64 improvements; bump private ABI.

## 2.5.0-beta — QMA and CLVS-ADT

- Quoted Member Access: `module.#"custom name"#(args)` and read access `module.#"name"#`.
- Functions, constructors and methods can use exact public names, including spaces, Unicode and punctuation.
- Preserve normal `function()`, `from #module# use {...}`, and normal dot calls. Initialized modules only; private exports remain inaccessible.
- Port 2.4.57 adaptive direct dense integer storage, sparse hash fallback, insertion order, and typed dictionary-update fusion. Start dense allocations at 16 values rather than 64.
- Keep alpha2 UTF-8 and Base64 improvements; update native ABI to private-6-adt-qma-cxx23-beta.
- Add QMA and ADT regression tests in typed and generic execution modes.

## 2.5.0-alpha2 — C++23 string performance

- Retain the 2.4.56 dictionary representation and C++23 migration from alpha1.
- Count UTF-8 character groups without allocating character objects, including in the typed VM and char validation.
- Encode Base64 and Base64URL into a pre-sized buffer, preserving byte semantics and padding.
- Direct string method calls avoid creating a temporary native callable, preserving module and argument checks.
- Replace deprecated filesystem::u8path with char8_t path conversion, guard NOMINMAX, and use Boost CONFIG mode.
- Rebuild native extensions with the matching alpha2 SDK/ABI.

## 2.4.56 — CLVS Compact / LCE

- Pure integer call frames, guarded recursion and fast defaults.
- Compact integer collections, native register loops, and 16-byte mixed scalar loop values.
- Dense and open-addressed indexes; UTF-8 string indexing and string-list loop specialization.
- Legacy fallback and regression tests for aliases, BigInt and SDK exposure.

## 2.4.51 — Documentation and static playground refresh

- Updated public project presentation, language reference and French introduction for the native LVM/LVS branch.
- Added a static example editor/playground that copies/downloads `.lmno` files; it does not execute Lumino in the browser.
- Reconciled rescon monitoring, LPM, lumWebsite and VS Code documentation with this branch.
- Documentation only: no new interpreter features, ABI updates or runtime tests are implied.

## 2.4.5 LVM optimization

- Compact typed opcodes, specialized arithmetic handlers, fused integer back-edge, and checked tight arithmetic loop kernels.
- Typed integer list get/set/append and string-key integer dictionary get/set.
- Indexed parameters for simple functions, direct named calls and fewer temporary scopes.
- Inline pure typed integer functions and standard unary math functions in compatible loops.
- Faster no-parameter methods and attribute compound assignments.
- New rescon fast-call counter and regression tests in both LVM modes.
- No syntax changes; ABI v5 retained.

## 2.4.4 Full LVM

- Removed AST execution; generic stack bytecode for the entire parser grammar.
- Functions and classes store compiled bodies, source imports compile on load.
- Retained specialized register LVM; added modulo, floor division and bitwise operations.
- LUMINO_VM=0 selects generic bytecode, not AST.
- Added disassembly, LVM instruction counts and generic loop counters.
- Native ABI v5; recompile DLLs.

## 2.4.3 unified LVS preview

- Replaced universal Val payload with type-specific objects throughout AST and native SDK.
- Small integers use int64_t; arithmetic promotes to BigInt on overflow.
- Direct list indexing avoids copying the list.
- LVM: floats, bool, if/else, replace/find/rfind; --lvm-opcodes.
- Native module ABI v4: rebuild existing binaries.

## LVS preview 1 — VS Code 2.4.3

- Separate typed register banks with compact small integers, lazy BigInt and reusable strings.
- Added string copy, concat, trim, upper/lower, lstrip/rstrip, capitalize and swapcase opcodes.
- Preserve old Val ABI and AST fallback; added VM/AST parity regression tests.

## 2.4-dev1 — experimental LuminoVM / VS Code 2.4.2

- Compile eligible integer for/while loops into in-memory register bytecode.
- Checked 64-bit arithmetic with arbitrary precision overflow fallback; no native ABI changes.
- Unsupported constructs use the original AST interpreter. Set LUMINO_VM=0 to disable the VM.
- rescon retains process-wide monitoring and exposes VM loop counts. No hard resource caps yet.
- Added parity/overflow tests and comparative CI benchmark.

## 2.4-dev1 — VS Code 2.4.1 benchmark

- `lumino --benchmark` measures loop iterations, string transformations, process memory, module initialization, internal startup and lex/parse times.
- VS Code command `Lumino: Run Benchmark`. Measurements depend on hardware; lex/parse is not C++ compilation time.

## 2.4-dev1 — Resource Control Update (preview)

- Portable package layout: internal metadata in `packages/int`, LPM installs in `packages/ext` (empty on fresh distributions).
- `rescon`: process memory, CPU/time metrics, module state and reports.
- Native built-ins remain compiled into the executable for this first stage; DLL migration and strict budgets are not yet implemented.
- Existing native package format and ABI retained for compatibility; old external store requires reinstall or manual migration.

## 2.3-dev3 — smanip / VS Code 2.3.3

- Integrated smanip namespace for string processing and data conversions, explicitly initialized. Existing direct string methods remain compatible.

## 2.3-dev3 / LPM 0.2.0-dev1

## String conversions / VS Code 2.3.1

- Added safe string-to-value conversions including `.dict()`, `.list()` and `.value()`.
- Retained legacy scalar conversion properties and existing native ABI.
- Added completion, snippets and regression tests.

- Load external native DLL/SO modules installed through LPM; separate lumWebsite from the core.
- lmpkg-2 native binary payloads, per-platform registry entries, ABI and SHA-256 verification.
- Python-inspired OS module: auto-initialization, system info, paths, environment, filesystem and shell.
- Keep lmpkg-1 source compatibility. Private C++ preview ABI, not a stable C ABI.

## 2.3-dev2 — Native website preview

- Built-in lumWebsite components, named arguments and container blocks.
- Local HTTP server with deferred native Lumino callbacks and generated HTML/CSS/JS.
- 25 API client methods with native WinHTTP/libcurl transport and JSON values.
- Static HTML export, explicit cookies only; production server and complete 2.2 parity remain future work.
- Keep LPM manifest compatibility 2.3-dev1.

## LPM 0.1.0-dev1 (Lumino 2.3-dev1)

- Native C++17 package manager with HTTPS/local registry, SHA-256 integrity, exact-version dependencies, package creation, installation, update, removal and verification.
- Installed source module discovery in Lumino.
- Local registry integration tests; Windows build workflow includes both executables.
- No native DLL packages, web module or automated publisher yet.

# Changelog

## 2.3-dev1 — Native preview

- C++17 native interpreter, based on the 2.1 C++ prototype.
- Literal tuples and tuple-only function arguments, including module calls.
- Deferred module registration and selective evaluation of custom module declarations.
- Added native filemgr backend with 34 named operations.
- Windows compilation batch, CMake build, CTest checks and GitHub Actions workflow.
- No Python runtime dependency. Optional Python test harness retained separately.
- Web components, HTTP, API and native VS Code packaging remain future work.
