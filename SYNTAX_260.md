# Lumino 2.6.0 syntax preview

```lumino
addm //Console, pkgExtension//
#[Console, pkgExtension]#.init()
function sum(a:(int), b:(int); return:(int)):{
    return a+b
}
class Counter:{
    var value:(int)=0
    function inc(; return:(VOID)):{self.value++}
}
function main(; return:(VOID)):{
    dynamique c=Counter()
    c.inc()
    Console.println(sum(c.value,41))
}
main()
```

The semicolon separates arguments from the explicit return type. With no arguments start with `;`. Functions and constructors use ordinary calls; `main()` is an ordinary function and is not called implicitly. `dynamique` declares a mutable initialized `any` value. Classes can use `class Child extends Parent:{...}`. Methods use `function` inside the class; `init` is the constructor.

Package extension methods are separate:

```lumino
pkgExtension.defin("double",(x:(int)),return:(int)):{return x*2}
Console.println(pkgExtension.method("double",(21,)))
```

`pkgExtension` replaces `lumlan`, and `Console` provides console I/O. See docs/packages/CONSOLE.md. The old `function("name",(...))` and `lumlan` are disabled by default; for migration only set `LUMINO_LEGACY=1` in the environment. The historical 2.5 tests use this mode; new syntax tests do not. Existing external packages can require migration. No implicit `main` or automatic package migration is introduced.

## Extension methods in another file

`mon_fichier.lmno`:

```lumino
addm //pkgExtension//
pkgExtension.init()
pkgExtension.defin("du unicode! 中文",(),return:(int)):{return 42}
```

`main.lmno`:

```lumino
addm //mon_fichier, pkgExtension, Console//
#[mon_fichier, pkgExtension, Console]#.init()
Console.println(mon_fichier.pkgExtension.method("du unicode! 中文",()))
```

The qualified call searches only exported pkgExtension methods of the initialized target module. Names are exact strings, including spaces, Unicode and punctuation; names starting with an underscore are private. Ordinary functions remain callable as `mon_fichier.ordinary()`. The old `#"name"#` member syntax is rejected by default and retained only with `LUMINO_LEGACY=1` for migration.

## Namespaces, inheritance and callbacks

Ordinary functions and package extension methods use separate names. Each `pkgExtension` object is bound to the importing scope. An exported view `module.pkgExtension` (including aliases and stored references) can only invoke public methods. Use `(value,)` for a single argument; `(value)` is not a tuple. Package methods are defined in the registry of the imported extension and capture their declaration scope.

```lumino
dynamique ext=mon_fichier.pkgExtension
ext.method("du unicode! 中文",())
from //mon_fichier// load {"du unicode! 中文" as greet}
greet()
```

A derived constructor explicitly invokes its parent with `super.init(args)`; a derived method can use `super.method(args)`. If a child declares no constructor, it inherits its parent's constructor. Keywords are reserved as declaration identifiers in the new syntax. Ordinary imports can also use `as` aliases in from-load.

Callbacks can use function references (`lw.button(onclick=clicked,...)` or `multitasks.thread(work,(42,))`). Multitasks still require functions bound in the root scope; closures and native objects are not transferred between interpreters. Deferred package callbacks use the bound extension view and an argument tuple.

## Direct selective imports

Neither selective form requires `addm`:

```lumino
from //math// load {sqrt}
from #Console# use {println(sqrt(49))}
var pi:(float)=from #math# use {pi}
```

`load` initializes the module once and binds the selected names in the current scope. `use` returns a selected value or call result and resolves only its dependencies when the module is not initialized. Neither implicitly binds the module name. An existing `addm` alias still takes precedence; a non-module or unset binding is an error. For persistent namespace access, retain `addm` and `.init()`.
