# Lumino 2.6.0-alpha2 syntax preview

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

`pkgExtension` replaces `lumlan`, and `Console` provides console I/O. See CONSOLE.md. The old `function("name",(...))` and `lumlan` are disabled by default; for migration only set `LUMINO_LEGACY=1` in the environment. The historical 2.5 tests use this mode; new syntax tests do not. Existing external packages can require migration. No implicit `main` or automatic package migration is introduced.
