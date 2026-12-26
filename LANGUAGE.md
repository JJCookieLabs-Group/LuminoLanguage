# Lumino 2.3-dev1 language reference

This reference covers the native development preview. See NATIVE.md for compatibility gaps and docs/packages/FILEMGR.md for file operations. The 2.2 Python release remains the reference for features not yet ported.

## Hello World

```lmno
addm //lumlan//
lumlan.init()
lumlan.cprint("Hello World!\n")
```

Comments use `^ ... ^`. Blocks use `:{ ... }`. Statements may be separated by newlines or semicolons. Strings can interpolate expressions using `\f{expression}`. `cprint` does not automatically add a newline.

## Variables and collections

```lmno
var x:(int)=2**1000
var title:(const string)="Lumino"
var temporary(tmp int)=1
var dynamic:(any)=TRUE
var numbers:(lst)=[1,2,3]
var point:(tuple)=(10,20)
var one:(tuple)=(5,)
var empty:(tuple)=()
var lookup:(dct)={"name":"Lumino"}
```

`var x=2` infers the type. Uninitialized typed variables cannot be read. Types include int, float, bool, string/str, char, byte, bytes, lst, tuple, dct, set, complex, any and void. `VOID`, `TRUE` and `FALSE` are literals. Integers have arbitrary precision; `long` and `list` are not types. Modifiers: const, tmp, global. `/%` is floor division, `/` normal division; `%` remainder; `**` power. Bitwise operators: BAND, BOR, XOR, BNOT, LSHIFT, RSHIFT. Logical operators: AND, OR, NOT (or `!`).

## Control flow and functions

```lmno
if (TRUE):{lumlan.cprint("yes\n")} else ():{pass}
for (i:(int)=0,i<5,i++):{lumlan.cprint(i,"\n")}
while (TRUE):{break:<"while">}
lumlan.defin(name:(string)="square",(x:(int)),return:(int)):{
    return x**2
}
var answer:(int)=function("square",(2,))
```

Use a tuple of arguments, including `()` with none and `(2,)` with one. `(2)` is a grouped expression, not a tuple. Return declarations use `return:(VOID)`, `return`, or a concrete type. Named function calls use `function("name",(args,))`. Short definitions, default parameters, lambda, classes, switch/case, try/except/finally, enum, targeted break/continue are also supported. See examples/ for details.

## Modules

```lmno
addm //math// as //m//
var result:(float)=from #m# use {function("sqrt",(25,))}
m.init()
var pi:(float)=m.pi
```

`addm` registers only. `.init()` makes all public members available and keeps state. `from #module# use {...}` can access a member without initializing the entire module. Standard modules: lumlan, math, random, time, filemgr, OS, smanip. Custom modules can live beside the entry source or in modules/. See NATIVE.md for selective-loading limitations. lumWebsite is not ported.

## Commands

`lumino FILE.lmno`, `lumino run FILE.lmno`, `lumino check FILE.lmno`, `lumino FILE.lmno --check`, `lumino new PROJECT`, `lumino docs`, `lumino --version`. With no arguments, starts the interactive console. On Windows the binary is called lumino.exe.

## String-to-value conversions

Use methods on a string, without importing a module:

```lmno
var raw:(string)='{"name":"Lumino","active":true,"items":[1,2,3]}'
var data:(dct)=raw.dict()
var items:(lst)="[1,2,3]".list()
var number:(int)="42".int()
var enabled:(bool)="false".bool()
var pair:(tuple)="(1,2)".tuple()
```

`.dict()` / `.dct()`, `.list()` / `.lst()`, `.tuple()`, `.set()`, `.bytes()`, `.int()`, `.float()`, `.bool()`, `.byte()`, `.char()`, `.complex()`, `.str()`, `.string()` and `.value()` are available. `.value()` infers the type of the parsed data. `dict` and `list` are method aliases only; declarations still use `dct` and `lst`. JSON booleans/null and Lumino TRUE/FALSE/VOID are accepted. Tuples, sets, single-quoted data and nested literals are supported. `.bytes()` expects integers 0–255, `.complex()` accepts a number or a pair (real, imaginary), `.char()` requires one character, and `.bool()` accepts boolean literals or 0/1. Old `.int`, `.float`, `.bool`, `.str` and `.string` property conversions retain their previous semantics; in particular `.bool` uses truthiness, but `.bool()` parses text. No code, expressions, variable references or function calls are evaluated. Malformed input and type mismatches raise errors. Data parser limits: 1 MiB, depth 64, 10,000 nodes, 4,096 characters per numeric literal.

## String manipulation module

Import `addm //smanip//` and call `smanip.init()` to use `value.smanip.method(...)`. See [SMANIP.md](docs/packages/SMANIP.md) for all methods, conversions and compatibility notes.
