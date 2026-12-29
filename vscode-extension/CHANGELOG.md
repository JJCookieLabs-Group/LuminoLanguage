## 2.6.3 — Runtime compatibility

- Update extension metadata for Lumino 2.6.3; source editing, run and debugging remain independent of the runtime.

## 2.6.2 — systcm completion

- Recognize the integrated System Command Module. No bundled runtime.

## 2.6.0 — stable language/run/debugger extension

- Add the ▶ Run Lumino File button and interactive terminal for saved .lmno files.

- Keep syntax highlighting and basic autocomplete; add source debugging via an external installed Lumino engine.
- No bundled executables, LPM, SDK or runtime DLLs. Remove package management, PATH editing, build tasks and automatic diagnostics from the extension.

## 2.6.0-alpha2 (preview)

- Native parser token positions with UTF-8 byte columns converted to editor UTF-16 ranges, including nested module lists and interpolations.
- Contextual syntax and migration suggestions, safe type-alias quick fixes, and explicit handling of positionless errors.
- Cancel pending and running checks on edits, close or configuration changes; debounce checks while typing and suppress stale results.
- Autocomplete the new multitasks pool and channel APIs.

## 2.5.13

- Compact two-bit UTF-8 indexing in both LVM execution modes.
- Faster generic string access, compact Unicode offsets and updated runtime distribution.

## 2.5.0 — Stable

- Bundle the RC5-based 2.5.0 runtime on Windows x64 with matching LPM and SDK.
- Preserve grouped import/initialization highlighting, completions, and single-file execution.

## 2.5.0-rc5

- RC5 runtime compatibility; retain RC4 grouped module syntax highlighting and completion.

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
- Remove redundant integer moves and fuse eligible packed-list updates.
- Sort packed integer lists directly; stable boxed fallback for other lists and sets.
- Resolve QMA module/instance members with one map lookup, without a persistent cache.
- Preserve beta2-R2 codecs, ALF, CLVS-ADT, QMA, filemgr isolation and C++23. Native SDK ABI label changes: rebuild native modules.

## 2.5.0-beta2

- Runtime performance preview; no new syntax.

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

## VS Code 2.4.55

- Fixed-size C++ array storage for CLVS tuples, including typed tuples.
- Direct sequence views for LVM and generic tuple reads, comparisons, length and search.
- Preserve legacy SDK virtual vector access through one-time materialization.

## VS Code 2.4.54

- CLVS ordered hash indexes for scalar dictionary keys and set members.
- No-copy list and tuple membership; typed integer list and tuple-read LVM specialization.
- Retain linear fallback for composite keys and native extensions, and the previous syntax.

## VS Code 2.4.53

- Typed or mixed list, tuple and set declarations, untyped dict declarations.
- Short const/tmp/global declarations, explicit control targets, .default(), single-argument shorthand and smanip.encode().
- Retain previous syntax and runtime ABI.

## VS Code 2.4.51

- Run standalone .lmno files without opening a folder; use a real interactive terminal in the file directory when no workspace folder owns that directory.
- Keep workspace tasks, trust checks, save-before-run, Stop, and output visible until Enter.
- Bundled native runtime remains 2.4.5 (ABI v5); extension-only fix.

## VS Code 2.3.3

- Integrated smanip namespace, completion, hover and documentation.

# Changelog

## VS Code 2.3.2

- Automatically register the bundled Windows runtime in the user PATH on trusted local startup.
- Refresh the managed entry on updates; add repair/removal commands and opt-out setting.
- Keep the 2.3.1 native engine and LPM binaries unchanged.

## String conversions / VS Code 2.3.1

- Added safe string-to-value conversions including `.dict()`, `.list()` and `.value()`.
- Retained legacy scalar conversion properties and existing native ABI.
- Added completion, snippets and regression tests.

## 2.3.0 (development preview)

- Native C++17 Lumino 2.3-dev3 and LPM 0.2.0-dev1 for Windows x64, with matching runtime DLLs and optional lumWebsite package.
- Module source and native C++ scaffolds, SDK, native compiler command, LPM build/install/verify commands.
- Native parser diagnostics, updated OS and installed source-module suggestions, snippets, docs.
- Removed Python runtime setup. Linux/external environments use configured native tools.
