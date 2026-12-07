# Lumino Value System — 2.4.3 unified preview

Both the AST and LVM use specialized value objects. Values carry a compact TypeID and only their own payload. A SmallInt stores int64_t; overflow promotes to BigInt. Strings, floats, bools, sequences, dictionaries, complex numbers, functions, classes, instances, modules, enums, callbacks and web elements have distinct payloads. VM banks continue to use unboxed registers. Old Val is a compatibility name for the abstract Value base, not the old aggregate.

LVM adds FloatMove/Add/Sub/Mul/Div, IntToFloat, floating comparisons, BoolMove/Not and boolean branches, simple if/else blocks inside eligible loops, StrReplace, StrFind and StrRFind. Short-circuit AND/OR is supported for boolean operands. Unsupported expressions, dynamic bindings, calls, collection operations and complex control flow still fall back to the AST. Use --lvm-opcodes to list opcodes. Set LUMINO_VM=0 for AST parity.

This does not eliminate all allocations: AST bindings and collections still hold shared_ptr<Value>, and function calls retain AST scopes. The native ABI has changed; rebuild all DLLs against the new SDK. No JIT or GC is added. Existing rescon process memory metrics apply to the whole runtime.
