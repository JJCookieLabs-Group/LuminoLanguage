# Lumino 2.5.4 engine changes

## Collection parameters

```lumino
addm //lumlan//
lumlan.init()
lumlan.defin("sum_list",(list items:(int)),return:(int)):{
    var total:(int)=0
    for (x:(int) in items):{total+=x}
    return total
}
lumlan.defin("lookup",(dict data,key:(string)),return:(any)):{
    return data[key]
}
assert(function("sum_list",([1,2,3],))==6)
assert(function("lookup",({"x":7},"x"))==7)
```

List, tuple and set shortcuts accept an optional element type (the default is
any). Dictionary parameters accept `dict d`, `dict d:(dct)` or
`dict d:(any)`; dictionaries do not yet have typed keys/values. Existing
`d:(dct)` and `l:(lst)` signatures remain valid.

## LAVS (Lumino Adaptive Value Specialization)

Eligible loops specialize existing any bindings by their actual scalar type
(int, float, bool, string) before running. A potentially type-changing write
or unsupported operation rejects that plan before execution. The existing
compact/generic fallback remains responsible for heterogeneous operations.
Overflow promotes integers as usual; errors preserve completed writes.

## Nested foreach

A nested loop over an existing homogeneous list or tuple can use the typed
register plan if the complete plan does not write to its source, including
through a collection alias. Otherwise the generic path creates the proper
snapshot at each entry. Nested string and dynamic matrix iteration remain
on the generic path where unsupported by the typed compiler.

## LVCS (Lumino Virtual Call Stack)

Eligible bytecode functions (named calls, simple expressions and structured
conditionals without local declarations or exception handlers) execute with
heap-backed call frames. Non-tail calls are bounded at 65,536 virtual frames.
Tail calls with matching scalar return contracts reuse the current frame.
Unsupported functions keep the existing guarded C++ call path. This is not
a fully flattened general exception/unwinding engine yet.

## Dictionary key snapshots

Structural keys (lists, tuples, sets, bytes, dictionaries) are recursively
snapshotted at insertion. Reading keys through iteration, keys() and items()
returns detached structural copies. Cyclic or excessively nested keys are
rejected. Values retain their original reference semantics. Sets retain
their existing element semantics. Native extensions accessing raw SDK
collection storage can still bypass these runtime rules.

Compatibility: set `LUMINO_MUTABLE_KEYS=1` before starting Lumino to retain
the old mutable-key behavior. This is intentionally a semantic change.
