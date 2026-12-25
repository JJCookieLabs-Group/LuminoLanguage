# Lumino 2.6.0-alpha2 — multitasks

Experimental built-in native threads. Import and initialize with `addm //multitasks//` and `multitasks.init()`. No worker is created until start. The 2.5.13 engine remains the base.

```lumino
addm //Console, multitasks//
#[Console, multitasks]#.init()
function square(x:(int); return:(int)):{return x*x}
var a:(int)=multitasks.thread("square",(12,))
var b:(int)=multitasks.thread("square",(13,))
multitasks.start(a)
multitasks.start(b)
multitasks.joinAll()
assert(multitasks.result(a)==144 AND multitasks.result(b)==169)
```

- thread(name, tuple): create a task and snapshot the root-level function, portable root values and arguments at creation; returns an integer ID.
- start(id): start a real OS thread. join(id): wait; joinAll(): wait for started tasks.
- status(id): CREATED, RUNNING, DONE, FAILED, CANCELLED.
- result(id): copy a completed result to the main interpreter; raises if failed or not done.
- getError(id): return worker error text or empty string.
- isAlive(id), active(), cpu_count(), current(), yield().
- stop(id): cancel an unstarted task only; returns FALSE for other states. No unsafe termination of running C++ threads.
- release(id): release a non-running task and stored result, joining first if necessary.
- At runtime exit, started workers are joined, including workers that have not yet completed.

Isolation: each worker has its own Runtime, scope, random generator, mutable values, code caches and thread-local GC. Scalar/acyclic list, tuple, dictionary, set and byte data are copied; aliases within the copied data graph are preserved. Root-level functions and supported internal modules (Console, pkgExtension, time, math, smanip, random, rescon, multitasks) are available. Classes, closures, other modules, native callback bindings, cyclic values, nested workers, console input and native DLLs in workers are not supported. An unsupported root binding is not copied; unsupported data nested inside portable collections causes an error. This is not a security sandbox. Process-wide resources and console output are shared; rescon measures process resources, not individual threads. Only task-local data mutations are visible to the worker. Use arguments and returned results for communication. No shared-memory synchronization, async, running cancellation, or process backend yet.

## Automatic packed integer storage sharing (experimental COW)

Packed integer lists, tuples, dictionaries and sets share reference-counted numeric backing across task creation, worker initialization and result copies. Each interpreter still owns its own Value wrapper, and writes detach the backing before mutation (copy-on-write). Ordinary aliases within one worker still observe its local changes; cross-worker aliases never do. Packed storage may materialize locally for operations requiring the generic representation. Mixed lists, non-packed dictionaries/sets, strings and other portable values retain the existing copy behavior. No new syntax, explicit pointers, or shared mutable memory API is introduced. The native SDK private ABI is bumped to 8 because packed table layout changed; rebuild native extensions with the matching SDK.

## Smart snapshots (experimental)

Before creating a task, Lumino walks the target function's ordinary and specialized bytecode and follows references to root functions, including recursive calls and default expressions. Only referenced root data bindings are transferred. Root-level functions and supported module bindings are still installed as before. Lexical shadowing is intentionally conservative and may retain extra values. Dynamic name calls, package method lookup, local definitions, imports, and unfamiliar instructions fall back to the full snapshot. This optimization does not add shared mutable memory. Unreferenced unsupported or cyclic root data is ignored; reachable unsupported data still fails. Set `LUMINO_MULTITASKS_SNAPSHOT=full` to force the old full-copy selection for diagnosis (packed integer COW still applies).
