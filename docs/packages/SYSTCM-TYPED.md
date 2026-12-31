# systcm — fixed-width types (2.6.5 experimental)

```lumino
addm //systcm,Console//
#[systcm,Console]#.init()
var x:(systcm.uint8)=255
var p:(systcm.ptr(systcm.int32))=systcm.alloc(systcm.int32,10)
p[0]=42
p[1]=100
Console.println(p[0]+p[1])
systcm.free(p)
```

| Type | Width | Range / representation |
|---|---:|---|
| `int8`, `uint8` | 1 | -128…127 / 0…255 |
| `int16`, `uint16` | 2 | -32768…32767 / 0…65535 |
| `int32`, `uint32` | 4 | -2147483648…2147483647 / 0…4294967295 |
| `int64`, `uint64` | 8 | -9223372036854775808…9223372036854775807 / 0…18446744073709551615 |
| `float32`, `float64` | 4, 8 | IEEE 754 binary32 / binary64 |

Use `systcm.` before the names. The types can also be imported as public symbols. Numeric values in fixed-width bindings use the existing VM number representation; each initialization, assignment, parameter, return and typed collection write is range-checked. Arithmetic expressions promote to ordinary `int` / `float`, so intermediate integers can exceed the target width, and any narrowing assignment is checked. `float32` rounds to binary32 on conversion; `float64` keeps binary64. Finite floating values outside the target finite range and non-integral or non-finite float-to-integer conversions are rejected. IEEE NaN and infinity are accepted as floating values. `int`, `float`, and `any` retain their existing semantics.

Type constructors are callable (`systcm.uint8(42)`). `systcm.cast(type,value)` performs the same checked conversion. `systcm.wrap(type,value)` explicitly wraps integer values modulo the width, with signed reinterpretation; floating types cannot wrap. `sizeof`, `alignof`, `min`, and `max` take an actual fixed-width type descriptor, e.g. `systcm.sizeof(systcm.int32)` returns 4. Alignment is the natural element width of the portable memory format (not a raw process address); float min/max are the lowest/highest finite values.

Typed pointers contain opaque allocation capabilities and use zero-based, non-negative indices. Allocation size is exactly element count times width (little-endian representation), initialized to zero. `reallocTyped(ptr,count)` returns a new capability, preserves the overlapping bytes, zero-initializes extended bytes, and invalidates the old capability and all aliases. `free` invalidates every alias; double frees and reads/writes after free fail. Out-of-bounds and wrong-element-type assignments are rejected. `memSize` reports byte count. The existing per-block 16 MiB, total 64 MiB and 1024-buffer limits are shared with the legacy allocation API. Raw integer handles cannot access a typed allocation. No raw address is exposed. Integer pointer reads and writes in eligible Typed/Optimized VM loops use checked register-plan operations; the same capability checks remain active. Floating-point pointers and unsupported loop shapes retain the generic execution path. Typed pointers cannot be transported into isolated multitasks interpreters. `alloc(bytes)` and all existing untyped memory functions remain supported; `alloc(type,count)` selects the new form.

This is an experimental interface; VM/bytecode and OLCompile compatibility must be validated independently before a stable release.

With wildcard imports, the same code can use the short annotations and function names:

```lumino
addm //Console,systcm// as #default#
#[Console,systcm]#.init()
var x:(uint8)=255
var p:(ptr(int32))=alloc(int32,10)
p[0]=42
println(p[0])
free(p)
```

The modules keep their original namespaces, and initialization is still explicit. Conflicting public names are errors; symbols imported from other modules are not automatically re-exported.
