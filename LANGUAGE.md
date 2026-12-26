# Lumino 2.1 language reference (experimental)

## Core syntax

```lmno
addm //lumlan//
lumlan.init()
var x:(int)=42
var limit:(const int)=100
var inferred=10
var dynamic:(any)=VOID
var globalValue:(global int)=1
var MAX:(global const int)=1000
if (TRUE):{
    var work(tmp int)=2
    var other:(tmp int)=3
    lumlan.cprint("value: \f{x+work+other}\n")
}
```

`const` requires an initial value and prevents rebinding or deletion of that binding. Mutable objects referred to by a constant can still change (shallow const). `tmp` removes the binding at block/function exit, including when a closure captures its scope. At module level it lives for that module's lifetime; in the REPL it persists until exit or explicit deletion. `global` refers to the current module, not other imported modules. `global tmp` is invalid. The old comma-separated modifier syntax also remains accepted. Untyped `var x=...` infers a fixed type; use `any` for dynamic typing. Variables are case-sensitive. `^...^` is a block comment, `XOR` is bitwise exclusive OR.

## Expressions and collections

Arithmetic: `+`, `-`, `*`, `/`, `/%` (floor division), `%`, `**`. `//` is reserved for module names. Bitwise operators: `BAND`, `BOR`, `XOR`, `BNOT`, `LSHIFT`, `RSHIFT`. Logical operators: `AND`, `OR`, `NOT`. Use `lst` for lists; `list` is not a type. No ternary, `range()`, `repeat`, or `do while`.

```lmno
var a=1
var b=2
a,b=b,a
a++
b--
a+=10
var max=b
if (a>b):{max=a}
var items:(lst)=[3,2,1]
items.sort()
items.reverse()
var words="  Hello  ".trim().lower()
var pair:(tuple)=tuple([1,2])
var unique:(set)=set([1,1,2])
var data:(bytes)=bytes([65,66])
var n:(byte)=255
var c:(char)="A"
var big:(int)=100000000000000000000000
var z:(complex)=complex(2,3)
enum Color:{RED,GREEN,BLUE}
var square:(any)=lambda(n):n*n
```

`int` has arbitrary precision, with no fixed bit width (limited by available resources). As in Python, decimal string conversions are subject to the runtime's integer-string digit limit. `byte` restricts values to integers from 0 to 255; `char` requires one Unicode code point. `tuple` and `bytes` are immutable. Enum members are named singleton values with zero-based `.index`. Lists and dictionaries support indexing; lists and strings support slices. `copy()` is shallow, `deepCopy()` is recursive, `contains()` tests membership, `find()` returns -1 when missing, and `count()` counts occurrences. Lists also support `insert()`, `del()`, `clear()`, `append()`, `pop()`, `sort()`, `reverse()`. Dictionaries support `add()`, `del(key)`, `clear()`, `keys()`, `values()`, `items()`. Text supports `replace`, `split`, `upper`, `lower`, `trim`, `find`, `join`, `startswith`, `endswith`. `\f{expression}` interpolates values in a string. `\\f{expression}` prints the marker literally.

## Control flow and functions

```lmno
var i=0
while (i<3):{i++}
switch (i):{
    case (3):{lumlan.cprint("three\n")}
    default:{pass}
}
for (j:(int)=0,j<5,j++):{pass}
for (item:(any) in [1,2,3]):{pass}
lumlan.defin("add",[a:(int),b:(int)],int):{return a+b}
lumlan.defin(name:(string)="twice",[n:(int)],return:(int)):{
    return n*2
}
var result:(int)=function("add",[2,3])
assert(result==5,"unexpected sum")
try:{raise("example")} except ():{pass} finally:{pass}
```

Switch executes the first matching case only (no fallthrough). A function header uses `return:(type)` or `return:(VOID)` (bare `return` in the header is equivalent to `return:(VOID)`). Inside the body use `return value` or bare `return` for no value. Call named functions using `function("name",[arguments])`. Direct calls remain available for constructors, anonymous functions, methods and module members. `break:<"while">`, `continue:<"while">`, `break:<"for">` and `continue:<"for">` target the nearest enclosing loop of the specified kind; `for in` counts as `for`. Arbitrary loop names are not yet supported. `pass` takes no target. `exit(0)` exits the program. Lambda expressions have a single expression body.

## Classes (experimental)

```lmno
lumlan.class(name:(string)="Counter"):{
    var value:(int)=0
    lumlan.defin("init",[start:(int)],VOID):{self.value=start}
    lumlan.defin("increment",[],VOID):{self.value++}
}
lumlan.class(name:(string)="DoubleCounter",extends=Counter):{
    lumlan.defin("increment",[],VOID):{self.value+=2}
}
var counter:(Counter)=DoubleCounter(10)
counter.increment()
lumlan.cprint("\f{counter.value}\n")
```

Each instance gets its own fields, including independently constructed mutable defaults. `init` is the optional constructor; `self` is implicit inside methods. Single inheritance supports overriding methods; an inherited constructor is used when no replacement is defined. Redeclaring inherited fields is not supported. There is no `super` syntax, access control, multiple inheritance or destructor yet. Legacy `lumlan.defclass` and `class("Name",...)` are retained experimentally; the legacy helper uses a separate default instance without invoking its constructor.

## Modules

`addm //myutils// as //m//` registers a module and its alias without executing its source. Standard modules take precedence; custom modules are found beside the entry script or in its `modules/` directory.

- `m.init()` executes the entire module once and keeps its public functions, variables and constants loaded. Aliases share the same state. Direct access such as `m.double(5)` requires initialization.
- `from #m# use {function("double",[5])}` executes just the requested member and the dependencies it actually needs, in a temporary scope. `from #m# use {pi}` retrieves a value. No `.init()` is required.
- If a module was fully initialized, selective access reuses its persistent state instead of unloading it. Otherwise each selective access starts with fresh module-level state. Returned objects or closures can retain their dependencies.
- Private members (names starting with `_`) cannot be selected externally. Circular initialization and dependency errors are detected.
- Selective custom modules support top-level declarations, functions, classes, enums, imports, `pass` and dependency `.init()` calls. Arbitrary top-level executable statements require full initialization, to preserve their order and side effects. An explicitly initialized dependency may remain loaded. Built-in language syntax (`lumlan.defin`, `lumlan.class`, `lumlan.cscan`) still requires `lumlan.init()`.
- Temporary Lumino bindings are not cached. Python libraries, native functions and objects retained by the program may remain in memory; immediate operating-system memory release is not guaranteed.

See `examples/selective_modules.lmno` for both modes.

## File management

`addm //filemgr//` registers the standard file manager. Use `filemgr.init()` for full loading or `from #filemgr# use {function("read",[path])}` for a selective call. See [FILEMGR.md](docs/packages/FILEMGR.md) for all 34 functions and their behavior. Relative paths refer to the current working directory.

## Commands

`lumino` opens the REPL. `lumino main.lmno` and `lumino run main.lmno` run a file. `lumino check main.lmno` and `lumino main.lmno --check` parse it without execution. `lumino new project` creates a basic project without overwriting an existing directory. `lumino docs` displays this reference. `--version` prints the version. Run `python -m unittest discover -s tests -v` to test the Python development pack.

Not yet implemented: yield/generators, async/await, threading, debugger, formatter, package manager, native compilation of Lumino source, and the planned graphics/web/game modules.
