# Lumino 2.6.3-dev2 — LMC2 and codeExtension

Development branch; not a replacement for the 2.6.2 stable release.

## CLI
```sh
lumino --compile main.lmno -o main.lmc
# Optional legacy file format: lumino --compile main.lmno -o old.lmc --format 1
lumino --verify main.lmc
lumino --info main.lmc
lumino --disassemble main.lmc
lumino main.lmc --option "hello world"
lumino main.lmno --option "hello world"
lumino check main.lmno
```
Without -o the compiled file is adjacent to source. Existing output is not overwritten.
Options after the input filename are **program arguments**, including --check.
Use the leading `check` or `--check` to validate instead of executing.

## codeExtension
```lmno
addm //Console, codeExtension//
#[Console, codeExtension]#.init()
function main(;return:(VOID)):{
    Console.println(codeExtension.args())
    if (codeExtension.hasArg("--option")):{
        Console.println("Option enabled")
    }
}
main()
```

| Member | Result |
|---|---|
| args() | Fresh list of command-line strings (excludes executable and script/module name) |
| argc() | Number of program arguments |
| arg(index) | Zero-based argument, error if outside bounds |
| hasArg(value) | Exact string membership |
| entry() | Absolute entry file or module name; empty in interactive mode |
| executable() | Runtime executable path |
| cwd() | Current working directory |
| version() | Runtime version |
| mode() | source, bytecode, module, debug or interactive |
| isCompiled() | True for compiled entry bytecode |
| defin(...) / method(name, tuple) | Existing package definition and invocation syntax |

`pkgExtension` is a compatibility spelling of the same scoped extension module.
The original name is retained internally for native/worker interoperability.
`module.codeExtension.method(...)` works with modules exporting methods.
This is the CLumino implementation; OLCompile needs an independent native adapter passing
its actual argc/argv, with mode native and isCompiled true.

## Format
LMC has no source payload and does not run the source parser when loaded. Header (24 bytes):
- 8 bytes magic: LMC NUL LVM LF
- little-endian uint32 format version (1 or 2), syntax mode (0 modern, 1 legacy)
- little-endian uint32 payload length and CRC32 of payload

LMC2 is the default output. It uses unsigned variable-length integers, shared string
and scalar constant pools, signed zigzag small integers, sign + little-endian bigint
magnitude, exact binary64, and instruction presence masks. Empty/repeated fields
are omitted. Pool references are bounded; mutable value wrappers are not shared by
different instructions. CRC32 uses a lookup table. LMC1 input remains readable.
Use `--format 1` for interoperability with the dev1 runtime.

On load, slots are reconstructed and structural/stack validation is performed.
The fast-function and virtual-frame plans are derived from bytecode. The typed
loop, inline-function, compact-call and local-register compiler inputs are also
reconstructed for recognized canonical instruction patterns, then compiled and
compared with the original generic instructions before enabling these plans.
Unknown patterns retain Generic LVM. No optimizer-specific pointers, arbitrary
register recipes, or second independent semantic program are embedded in LMC2.
This deliberately preserves checked fallback behavior; full optimizer parity for
all language constructs is not yet guaranteed.

This is not a native executable, sandbox, code encryption, or digital signature.
CRC32 detects corruption, not authenticity. Only execute trusted LMC files as
with trusted LMNO programs.

## Modules
Source-free compiled modules can be placed next to the caller, in modules/, or in the
existing external package directory. If both same-directory .lmno and .lmc exist, source
wins. Explicit .init(), from-load and lazy from-use work for declaration-only modules.
Top-level executable statements still require explicit .init(), as with source modules. LPM's registry format
and bundled packages/int metadata are not migrated yet. Native packages still need the
matching ABI and platform. LMC1 is experimental and will reject unknown format revisions.
