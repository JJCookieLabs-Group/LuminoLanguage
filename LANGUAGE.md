# Lumino 2.6.0

The preview syntax is described in [SYNTAX_260.md](SYNTAX_260.md) and [docs/packages/CONSOLE.md](docs/packages/CONSOLE.md). The following reference describes 2.5 syntax; legacy scripts require `LUMINO_LEGACY=1` until migrated.

> Lumino 2.5.0 Stable: RC5 HPE runtime. Native extensions require the matching SDK and toolchain.

# Lumino 2.5.0 — Language reference

This reference describes Lumino 2.5.0 on the native C++23 runtime. Historical feature labels are retained. The grammar is not identical to the Python-era Lumino 2.1/2.2 grammar.

## Basics

~~~lmno
^ Comments are wrapped in carets. ^
addm //lumlan//
lumlan.init()
var message:(string)="Hello"
lumlan.cprint("\f{message}, Lumino!\n")
~~~

Use `:{ ... }` for blocks; newlines or semicolons separate statements. `cprint` does not add a newline automatically. String interpolation uses `\f{expression}`.

## Variables and values

~~~lmno
var x:(int)=2**1000
var title:(const string)="Lumino"
var temp(tmp int)=7
var active:(bool)=TRUE
var anything:(any)=VOID
var numbers:(lst)=[1,2,3]
var point:(tuple)=(10,20)
var singleton:(tuple)=(5,)
var empty:(tuple)=()
var lookup:(dct)={"name":"Lumino"}
var collection:(set)=set([1,1,2])
~~~

Type inference is supported (`var n=2`). Typed uninitialized variables cannot be read. Types: `int`, `float`, `bool`, `string` / `str`, `char`, `byte`, `bytes`, `lst`, `tuple`, `dct`, `set`, `complex`, `any`, `void`. Literals: `TRUE`, `FALSE`, `VOID`. Modifiers: `const`, `tmp`, `global`. `list` and `long` are not declaration types.

`int` supports arbitrary precision. `/%` is floor division, `/` is normal division, `%` modulo and `**` exponentiation. Logical operators are `AND`, `OR`, `NOT` (or `!`). Bitwise operators: `BAND`, `BOR`, `XOR`, `BNOT`, `LSHIFT`, `RSHIFT`.

## Control flow

~~~lmno
if (TRUE):{
    lumlan.cprint("yes\n")
}else (if (FALSE)):{
    lumlan.cprint("no\n")
}else():{
    pass
}
for (i:(int)=0,i<5,i++):{lumlan.cprint(i,"\n")}
var j:(int)=0
while (j<5):{j++}
while (TRUE):{break:<"while">}
~~~

Bare and targeted `break` and `continue`, `switch/case/default`, `try/except/finally`, `raise`, `assert` and `enum` are available.

## Named functions and tuple arguments

~~~lmno
lumlan.defin("sum",(a:(int),b:(int)),int):{
    return a+b
}
var answer:(int)=function("sum",(2,3))
~~~

Named functions accept `()` for zero arguments, `(2)` or `(2,)` for one argument, and `(2,3)` for two arguments. The single-argument shorthand applies only to `function(...)` calls (including `lumlan.function` and selective imports); outside this context `(2)` remains an integer, not a tuple. Existing tuple variables remain valid argument packs: `function("sum",args)` and `function("sum",(args))` unpack a tuple. To pass a tuple itself as one argument, use `(args,)`. A list may be passed as a single argument with `function("f",([1,2]))`, but a bare list is not an argument pack. A bare scalar such as `function("f",2)` remains invalid. Return declarations may be `return:(VOID)`, `return` or a concrete type. Default parameters, lambdas and recursion are supported. General named call arguments are **not** supported for arbitrary user functions; `lumWebsite` has its own supported named-argument syntax.

## Classes

~~~lmno
lumlan.class(name:(string)="Counter"):{
    var value:(int)=0
    lumlan.defin("init",(start:(int)),VOID):{self.value=start}
    lumlan.defin("inc",(),VOID):{self.value++}
}
var c:(Counter)=Counter(0)
c.inc()
~~~

Methods, instances and single inheritance are supported.

## Module imports

~~~lmno
addm //math// as //m//
var root:(float)=from #m# use {function("sqrt",(25,))}
m.init()
var pi:(float)=m.pi
~~~

`addm` registers a module; `.init()` initializes it persistently; selective `from #module# use {...}` accesses members without full initialization when permitted. A preceding `addm` is optional for selective use; existing lexical module aliases take precedence over a direct module name. Neither selective form implicitly declares the module namespace. User modules can be placed beside the entry file or in `modules/`. Native OS-level unloading is not available.

**Built-in modules in this branch:** `lumlan`, `math`, `random`, `time`, `filemgr`, `OS` (auto-initialized), `smanip` and `rescon`. `lumWebsite` is a **separately installed native package**, not a built-in module.

### Selective eager imports: from-load (2.5.5)

~~~lmno
from //math// load {sqrt, sin, pi}
from //lumlan// load {cprint}
cprint(sqrt(81), "\n")
cprint(pi, "\n")
~~~

`from //module// load {name1, name2, ...}` loads and initializes one module (once per runtime), then binds only the requested public members in the current lexical scope. There is no implicit module alias. Values and collections retain normal Lumino reference semantics; imported named functions are callable directly or through `function("name", (arguments,))`. The direct-call adapter is a native callable, not a new Lumino function declaration. A trailing comma is allowed. Empty lists, duplicate names, private names, unknown exports and conflicting local declarations are rejected. All member lookups succeed before any requested name is bound; module initialization may have side effects even if a member is missing. Wildcard syntax is not supported by this selective form.

### Default imports (2.6.5 experimental)

`addm //Console,math// as #default#` keeps the original module names. Symbols become available in the lexical scope after each module is initialized (for example `#[Console,math]#.init()`); an already initialized module exports immediately. Native public identifier exports and source-module public functions, classes, enums, constants and initialized variables are bound without their namespace. Imported symbols are not re-exported by wildcard imports. Public pkgExtension methods with unique ordinary identifier names are callable directly after wildcard import; methods with spaces, Unicode or reserved spellings still use the qualified method or a quoted selective import with an alias. Private names, implicit builtin constructors, imported module namespaces and the synthetic `init()` lifecycle member are excluded. Name collisions with existing lexical bindings, another module, or the retained namespace raise an ImportError before any member of that module is bound. For example, `addm //time// as #default#` conflicts with the retained `time` namespace; use a qualified or selective import instead. Re-importing the same unchanged exports is idempotent.

### Dot namespace (2.6.5 experimental)

```lumino
addm //Console,math// as .
.init()
.println(.sqrt(81))
```

`as .` imports the named modules into a separate lexical default namespace, retains the ordinary module names, and does not inject bare names. `.init()` initializes all registered default modules in import order. `#[time,.]#.init()` mixes ordinary and default initialization. Adding another default module requires calling `.init()` again; duplicate public names between modules raise an ImportError, even if they have not been called. Private and re-exported names are excluded as for `#default#`. Local functions and variables may share names with dot members. Qualified calls and the previous `#default#` syntax continue to work. In a source using dot syntax, a dot at the beginning of a new line starts a new expression; keep an ordinary member chain on one line. Use a semicolon between adjacent expressions on the same line.

### Lumino Assembly (.lasm)

`lumino program.lasm` assembles and executes in memory. Canonical code runs through LumVM as validated LMC2; experimental legacy backward-jump and local assembly operations use the separate LASM stack engine when they cannot be lowered, with no retry after execution starts. `lumino --compile program.lasm -o program.lmc` produces only canonical LMC2, so unsupported legacy opcodes are a compile error. `lumino check program.lasm` validates the input. Canonical decimal `CONST` supports signed BigInt up to the LMC2 magnitude limit of 32768 bytes; the separate legacy LMCX stack engine intentionally rejects literals outside signed int64, instead of truncating them.


This is eager rather than lazy: `from #module# use {...}` remains the lazy single-expression mechanism, and `addm` still binds the module itself. Syntax-specific module operations (such as `lumlan.defin`, `lumlan.cscan`, and string methods on `smanip`) continue to use their existing syntax.

### File and OS examples

~~~lmno
addm //filemgr//
filemgr.init()
filemgr.write("note.txt","Hello\n")
var content:(string)=filemgr.read("note.txt")
addm //OS//
var here:(string)=OS.getcwd()
~~~

See [docs/packages/FILEMGR.md](docs/packages/FILEMGR.md) (34 operations) and [docs/packages/OS.md](docs/packages/OS.md).

### String parsing and smanip

~~~lmno
var data:(dct)='{"name":"Lumino","active":true}'.dict()
var items:(lst)="[1,2,3]".list()
var number:(int)="42".int()
var enabled:(bool)="false".bool()
var pair:(tuple)="(1,2)".tuple()
addm //smanip//
smanip.init()
var cleaned:(string)="  hello  ".smanip.trim().smanip.upper()
~~~

`.dict()` / `.dct()`, `.list()` / `.lst()`, `.tuple()`, `.set()`, `.bytes()`, `.int()`, `.float()`, `.bool()`, `.byte()`, `.char()`, `.complex()`, `.str()`, `.string()` and `.value()` parse data and **do not evaluate code**. The parser accepts JSON booleans/null and Lumino literals and enforces limits. Older conversion properties such as `.bool` use historical semantics (e.g. truthiness), which differ from calling `.bool()`. See [docs/packages/SMANIP.md](docs/packages/SMANIP.md).

### Resource monitoring

~~~lmno
addm //rescon//
rescon.init()
var current_memory:(int)=rescon.memory()
var summary:(dct)=rescon.report()
~~~

`rescon` provides process memory, time/CPU and VM counters, **not** memory/time enforcement. See [docs/packages/RESCON.md](docs/packages/RESCON.md).

## LuminoVM and LVS

The parser produces an AST for compilation, but the **2.4.4+ LumVM does not execute AST nodes**. Generic stack bytecode runs the full grammar; eligible loops may use typed register execution and checked arithmetic kernels. The LVS uses specialized value objects; small integers promote to arbitrary precision on overflow. **No JIT or persistent bytecode files.**

`LUMINO_VM=0` disables typed specialization only and retains generic bytecode execution. Diagnostics: `--lumvm-opcodes`, `--lumvm-disassemble FILE.lmno`; counters through `rescon`. See [LVS.md](LVS.md).

## CLI and tools

~~~text
lumino FILE.lmno
lumino run FILE.lmno
lumino check FILE.lmno
lumino FILE.lmno --check
lumino new PROJECT
lumino docs
lumino --version
lumino --benchmark
~~~

No-argument `lumino` opens the interactive console. On Windows the binary is `lumino.exe`. A saved `.lmno` file can be launched directly by the VS Code 2.5.0 extension (trusted window, Ctrl+F5).

## Known limitations

Native DLL/SO packages require the matching **private ABI revision 9 on this experimental alpha2 branch** (see NATIVE-SDK.md) and toolchain. They run with the user's privileges, and neither the loader nor `rescon` provides a security sandbox. `lumWebsite` supports local development HTTP, not production hosting. Unicode semantics and some Python-era behaviors are incomplete. See [NATIVE.md](NATIVE.md), [docs/packages/WEBSITE.md](docs/packages/WEBSITE.md) and [NATIVE-SDK.md](NATIVE-SDK.md).

**Beginner-friendly walkthrough:** [Guide-Lumino.md — French 2.5.0](Guide-Lumino.md). **Static code playground:** [playground/](playground/).

In 2.4.53, `.smanip.encode(encoding)` produces Base64/Hex text or bytes for UTF-8, UTF-16, UTF-32, ASCII and Latin-1. See [docs/packages/SMANIP.md](docs/packages/SMANIP.md).

## Explicit control targets and default parameters (2.4.53)

```lmno
lumlan.defin("power",(x:(int),n:(int).default(2)),return:(int)):{
    <"power">:return x**n
}
assert(function("power",(5))==25)
assert(function("power",(5,3))==125)

for(i:(int)=0,i<10,i++):{
    if(i==2):{<"for">:continue}
    if(i==8):{<"for">:break}
}
```

The suffix `.default(expression)` declares a parameter fallback, evaluated when that argument is omitted using the existing default-argument semantics. The old `default(n:(int)=2)` syntax remains supported. The type notation `:(type)` is unchanged.

A named return is checked against the enclosing function at parse time. `<"f">:return` returns without a value. Ordinary `return value` and `return` remain valid. For break and continue, the quoted target is either `"for"` or `"while"` and selects the nearest enclosing loop of that kind in the same function. The previous `break:<"for">` and `continue:<"while">` forms are retained. Bare `break` and `continue` select the innermost enclosing loop, including foreach. A for-continue runs the update before the next test. Invalid targets and loop controls outside a loop are rejected. There are no arbitrary loop labels. Eligible loops compile these controls into direct typed LumVM jumps; unsupported operations retain generic execution.

## Declaration shortcuts (2.4.53)

```lmno
const PI:(float)=3.14159265
tmp counter:(int)=0
global score:(int)=0
list numbers:(int)=[1,2,3]
list mixed=[1,"hello",TRUE]
list empty
dict player={"name":"Lumino","score":0}
dict empty_dict
```

The modifier declarations are aliases of `var name:(const type)`, `var name:(tmp type)`, and `var name:(global type)`; the optional `var` keyword is also accepted before the identifier. Existing modifier and scope semantics are preserved (const prevents rebinding, not mutation of a contained object). List declarations produce the existing `lst` type. With an element type, initialization, reassignment, indexed assignment, append, insert and add enforce that type using existing conversions. The constraint belongs to the resulting list object and is preserved by aliases. Assigning an unconstrained list to a typed binding creates a checked shallow copy. No element type or `:(any)` permits heterogeneous values. Without an initializer, list and dict declarations create empty collections. Dictionaries have no type annotation in this shorthand and use the existing `dct` semantics. Old declarations remain supported.

Native extensions that directly modify the SDK's raw collection vector can bypass typed-list checks; this release does not change the existing native ABI. Typed lists are excluded from the specialized integer-list optimizer to preserve the constraints.

## Tuple and set declarations

```lmno
tuple coordinates:(int)=(1,2,3)
tuple mixed=(1,"text",TRUE)
set ids:(int)={1,2,3}
set mixed_set={1,"text"}
tuple empty_tuple
set empty_set
```
The optional type constrains elements, including reassignment and set mutation. Tuples remain immutable. Set literals use braces without key/value pairs; ordinary `{}` remains a dictionary, except as an empty initializer of a set declaration. Existing `set(iterable)` and `tuple(iterable)` constructors and old declarations remain valid. Native SDK raw vector writes can bypass constraints as in 2.4.52.

## Quoted Member Access (QMA, 2.5.0-rc2)

Use a literal, double-quoted member name after a dot: `module.#"name"#(arguments)`.
The name is decoded using the same escape rules as a function declaration. It is not interpolated or normalized. Names are case-sensitive. Initialize imported modules with `.init()` before using QMA, just as with ordinary member calls. Module names beginning with `_` remain private; empty names are rejected.

Example `calculs.lmno`:
~~~lmno
addm //lumlan//
lumlan.init()
lumlan.defin("Calculer la somme",(a:(int),b:(int)),int):{return a+b}
lumlan.defin("x²",(x:(int)),int):{return x*x}
~~~
Example `main.lmno` in the same directory:
~~~lmno
addm //lumlan//
addm //calculs//
lumlan.init()
calculs.init()
lumlan.cprint(calculs.#"Calculer la somme"#(12,30),"\n")
lumlan.cprint(calculs.#"x²"#(5),"\n")
~~~
QMA can call imported classes and instance methods, and read existing attributes and exports without parentheses. This release does not provide quoted assignment targets, quoted type annotations, or dynamically computed names inside QMA. Use `any` for variables storing classes with non-identifier names. Ordinary `function("name",(...))` and `from #module# use {...}` remain valid.
QMA is compiled to generic LumVM member access with the literal name in the call site. It does not use a new inline cache or typed-call optimization. Ordinary built-in syntactic special cases (such as `cscan` and `del`) are not dispatched on QMA calls. A public module function named `init` can be called via QMA after normal module initialization.


### Multi-module imports and initialization (2.5.0-rc4)

~~~lmno
addm //lumlan, math, time// as //math: m, time: clock//
#[lumlan, m, clock]#.init()
lumlan.cprint(m.sqrt(81), "\n")
~~~

Both forms expand to the ordinary statements in left-to-right order, in the same scope. Aliases are optional; unlisted modules keep their original names. The group initializer uses the **bound names**, including aliases, and takes no arguments. Repeated initialization remains idempotent. Imports, initialization and failures retain the normal sequential behavior (no rollback). Empty lists, duplicates, unknown alias sources and conflicting bindings inside a list are rejected. The older `addm //math// as //m//` syntax remains supported. `#[...]#.init()` is a statement, not an expression.

## Lumino 2.5.6 — numeric correctness and cycle collection

- Integer division rounds the exact wide-integer ratio to binary64, instead of independently converting huge operands to infinity.
- Subnormal float literals are accepted; float text is shortest round-trip binary64, preserving the decimal marker for whole floats.
- NCV comparison also rejects non-finite complex components; traversed values inside collections are checked even when comparing a collection to itself.
- Structural equality uses a work list and remembered pairs, so equal cyclic lists and dictionaries compare equal; unordered structural-key matching has a controlled nesting limit.
- Slice bounds clamp before narrowing to int64. Repeating an empty string or list does not loop.
- The conservative cycle collector supplements shared ownership, preserving reachable closures, class instances and containers. Opaque native captures are considered roots, and third-party native extensions disable automatic and explicit collection for safety.
- `rescon.gc_collect()` returns the number of tracked graph nodes collected (values and scopes), `rescon.gc_enabled()` reports availability. These are not OS memory limits; allocator working sets need not immediately shrink.


## Developer tools (2.6.5-alpha18)

- `lumino program.lmno --stack-trace`: report the observed function stack on an unhandled runtime error. Optimized fused/inlined calls may not have separate frames; tail transfers replace the current frame; source line markers are preserved.
- `lumino profile program.lmno` (or `lumino profile --json program.lmno`): report per-function call counts, self and inclusive durations, min/max/mean and boxed allocation traffic. Counts and shallow object bytes are cumulative; they are not retained heap size and exclude payload buffers, allocator overhead and external libraries. The final main-root managed estimate attributes reachable managed backing storage to types, with shared storage counted once. It is not a heap peak, omits native opaque captures and worker roots, and is bounded to 500,000 nodes. Process RSS is reported separately. LVCS transfers are timed as bounded call segments; fused/unobserved calls are not individually timed.
- `lumino --inspect program.lmno` (also .lasm/.lmc): inspect bytecode blocks, instructions, operands, source markers and opcode counts without executing code.
- VS Code debugger: inspect caller frames and bounded nested read-only variables. Normal runs do not enable profiling or debugging.

## Execution modes (2.6.5-alpha21)
- Normal: `lumino program.lmno` compiles eagerly. Source files below 128 KiB keep the in-memory strategy; at 128 KiB or more the runtime automatically uses a private temporary mapped LMC2 image in `./#lumcache#/` (relative to the current working directory) when available. Temporary images are removed on exit; existing files are untouched. `LUMINO_DISK_TEMP_DIR` remains an explicit directory override. If disk preparation fails, compact in-memory execution is used instead. Unsupported compact images retain ordinary compilation. All source is validated before execution; runtime errors do not trigger retries.
- `--disk-cache`: compile the complete source into a temporary mapped bytecode image.
- `--progressive-run`: parse, compile and execute complete statements progressively; effects before a later syntax error are not rolled back.
- `--low-memory`: reduce working memory; may be combined with either strategy. Source files of 64 KiB or more default to the same automatic local mapped bytecode in this mode, with compact RAM fallback if unavailable.
- OLCompile AOT remains a separate native compiler.

Disk and progressive strategies are mutually exclusive and apply to source files only. Removed run flags are rejected before execution. Profiling is a separate developer command, not an execution mode. OptVM, GenVM and TypVM remain unchanged.

**LumVM** is the Lumino Virtual Machine (formerly LVM). Its three execution modes are **OptVM** (Optimized), **GenVM** (Generic), and **TypVM** (Typed). The rename does not change compiled `.lmc` files or existing runtime settings. The previous diagnostic flags `--lvm-opcodes` and `--lvm-disassemble` remain aliases.

### Experimental compact typed collections (2.6.5-alpha21)

Explicitly typed empty float and bool lists can use contiguous `vector<double>` or `vector<uint8_t>` storage. An escaped scalar uses its original boxed reference; a bounded sparse weak-reference index preserves live aliases. Unsupported operations and dense aliasing promote to the legacy representation. Existing integer compact storage and native SDK layouts remain unchanged. This is not a global typed-value-pool migration.
