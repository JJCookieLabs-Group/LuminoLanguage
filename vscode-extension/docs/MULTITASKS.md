# Lumino 2.6.0-alpha2 — multitasks

Experimental built-in native threads. Import and initialize with `addm //multitasks//` and `multitasks.init()`. No OS worker is created until start; an available pool thread is reused. The 2.5.13 engine remains the base.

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
- start(id): schedule on a bounded, reusable native thread pool. join(id): wait; joinAll(): wait for started tasks.
- status(id): CREATED, RUNNING (including queued work), DONE, FAILED, CANCELLED.
- result(id): copy a completed result to the main interpreter; raises if failed or not done.
- getError(id): return worker error text or empty string.
- isAlive(id), active(), cpu_count(), current(), yield().
- stop(id): request cooperative cancellation of a created, queued or executing task; returns FALSE if already requested or terminal. No unsafe thread termination.
- release(id): release a non-running task and stored result, joining first if necessary.
- At runtime exit, started workers are joined, including workers that have not yet completed.

Isolation: each worker has its own Runtime, scope, random generator, mutable values, code caches and thread-local GC. Scalar/acyclic list, tuple, dictionary, set and byte data are copied; aliases within the copied data graph are preserved. Root-level functions and supported internal modules (Console, pkgExtension, time, math, smanip, random, rescon, multitasks) are available. Classes, closures, other modules, native callback bindings, cyclic values, nested workers, console input and native DLLs in workers are not supported. An unsupported root binding is not copied; unsupported data nested inside portable collections causes an error. This is not a security sandbox. Process-wide resources and console output are shared; rescon measures process resources, not individual threads. Only task-local data mutations are visible to the worker. Use arguments, returned results and bounded channels for communication. No shared mutable memory, async, or process backend yet.

## Automatic packed integer storage sharing (experimental COW)

Packed integer lists, tuples, dictionaries and sets share reference-counted numeric backing across task creation, worker initialization and result copies. Each interpreter still owns its own Value wrapper, and writes detach the backing before mutation (copy-on-write). Ordinary aliases within one worker still observe its local changes; cross-worker aliases never do. Packed storage may materialize locally for operations requiring the generic representation. The extended COW below also covers eligible long strings and flat mixed scalar collections. No explicit pointers or shared mutable memory API is introduced.

## Smart snapshots (experimental)

Before creating a task, Lumino walks the target function's ordinary and specialized bytecode and follows references to root functions, including recursive calls and default expressions. Only referenced root data bindings are transferred. Root-level functions and supported module bindings are still installed as before. Lexical shadowing is intentionally conservative and may retain extra values. Dynamic name calls, package method lookup, local definitions, imports, and unfamiliar instructions fall back to the full snapshot. This optimization does not add shared mutable memory. Unreferenced unsupported or cyclic root data is ignored; reachable unsupported data still fails. Set `LUMINO_MULTITASKS_SNAPSHOT=full` to force the old full-copy selection for diagnosis (packed integer COW still applies).

## Reusable thread pool

The main interpreter lazily grows an OS-thread pool when tasks are started.
A finished task releases its completion state independently of the OS
thread: its worker can execute another task without creating a new thread.
Each invocation uses an isolated Runtime context, optionally reusing the clean worker shell, and resets task-local
GC, call-depth and current-task state at teardown.

Default maximum: 64 pool threads. Set the environment variable
`LUMINO_MULTITASKS_POOL_SIZE` to an integer from 1 to 1024 before starting
Lumino to choose another bound. The task table still holds at most 1024
created/started/completed entries until released. The queue is FIFO;
`status(id)` and `active()` include queued and executing tasks.
`poolSize()` reports the number of created reusable OS threads;
`poolLimit()` reports the configured maximum. Both are main-only.
Idle workers remain until runtime exit. `stop(id)` cancels CREATED and queued tasks immediately and requests cancellation of executing tasks. `joinAll()` waits for queued and executing tasks;
runtime exit likewise waits for all started work.

## Bounded channels

Channels are main-created queues of detached portable Lumino values, shared
only by integer handle among the main interpreter and its isolated workers.
They are **not shared mutable object pointers**. Sending snapshots a value
and receiving copies it into the receiver's own interpreter. Alias identity
inside one message is preserved, while successive messages and workers are
isolated. The same transfer restrictions as `thread`/ `result` apply.

```lumino
addm //Console, multitasks//
#[Console, multitasks]#.init()
function produce(ch:(int); return:(VOID)):{
    assert(multitasks.send(ch,[1,2,3],2))
    multitasks.close(ch)
}
var ch:(int)=multitasks.channel(1)
var t:(int)=multitasks.thread(produce,(ch,))
multitasks.start(t)
var message:(tuple)=multitasks.receive(ch,2)
if(message[0]):{Console.println(message[1])}
multitasks.join(t)
multitasks.release(t)
multitasks.releaseChannel(ch)
```

- `channel(capacity)`: create an empty channel; capacity is 1–1024 values (not bytes), maximum 256 retained channels.
- `send(id, value[, timeout]) → bool`: TRUE on enqueue; FALSE if closed, full with no waiting, or timed out. Copy the message at call time. Portable data only.
- `receive(id[, timeout]) → tuple`: `(TRUE, value)` when a queued message is delivered; `(FALSE, VOID)` when no value is available, the channel is closed and drained, or waiting times out. This distinguishes a legitimate sent VOID from no message.
- `close(id) → bool`: TRUE when closing for the first time, FALSE if previously closed. Wakes waiting senders and receivers; buffered messages are still receivable. Send after close returns FALSE.
- `channelSize(id) → int` and `channelClosed(id) → bool`: current queue length and closed state.
- `releaseChannel(id)`: main-only, dispose an already closed, drained channel. Previously released handles raise an error.

Timeouts are optional finite numbers of seconds, default 0 (nonblocking),
maximum 10. A timeout bounds the queue wait, not copying the message or
scheduler delay. Either interpreter may send, receive, inspect or close;
only the main interpreter creates and releases. Avoid waiting for a
producer queued behind all occupied pool workers: a timeout prevents one
channel call from waiting forever, but user-written infinite loops can
still deadlock. Increase the pool limit for communicating worker groups
or coordinate bounded/nonblocking exchanges. Nothing automatically
cancels a running worker when a channel closes.

## Extended copy-on-write snapshots (2.6.0 alpha2)

Long strings (at least 256 bytes) keep an immutable, reference-counted UTF-8 payload across snapshot and result copies. The source retains its ordinary buffer; transferred wrappers can read their shared immutable bytes. Internal in-place append and the legacy SDK mutable-reference accessor detach. Short strings remain cheap inline copies.

Flat scalar-only lists, dictionaries and sets with at least 32 entries can cache an immutable snapshot payload and share it across worker and result wrappers. The payload contains no Value pointers or GC edges. Length, list indexing and dictionary lookup/membership read the frozen representation directly. Ordered dictionary/set behavior and numeric-equivalent keys are preserved. A mutable collection access materializes private local wrappers; operations requiring a legacy collection view may materialize on read too. Typed lists/sets keep their element constraints. Source snapshots are revalidated before reuse to catch retained raw-reference changes.

Nested mutable collections, shared/aliased scalar wrappers, unsupported values, small collections, and builds with native collection optimizations disabled retain the existing graph-copy path. Large strings and eligible flat collections nested within a graph can still benefit; aliases between mutable objects within that graph remain preserved by the normal memoized copier. This is not arbitrary shared mutable memory and it does not change the restrictions on cyclic/unsupported transferred data.

The private native SDK ABI is bumped to 9 because the Value virtual interface and internal layouts changed. Native DLLs/extensions must be rebuilt with the new SDK. Native SDK loading remains incompatible with multitasks.


## Cooperative cancellation and time limits

`multitasks.stop(id)` cancels an unstarted or queued task immediately; an executing task receives a cancellation request, accepted once. It remains RUNNING until it reaches a cooperative checkpoint. `join(id)` waits for termination; terminal status is CANCELLED and `getError(id)` explains why. `result(id)` raises. A cancelled task cannot restart. Tasks which already finished are not cancelled.

Set a wall-clock timeout before start using `multitasks.setTimeout(id, seconds)` (0 = unlimited, finite range 0–86400 seconds). Time counts from start, including time queued. Queued work expires when dispatched or when observed/joined; join cannot be blocked by an expired queued task. Running code checks at bytecode/loop checkpoints, function calls, sleep and channel waits. Cancellation bypasses Lumino except/finally blocks so user code cannot override it; C++ stack cleanup still runs. This is not a hard real-time limit: a long indivisible native operation or interpreter cleanup may delay termination. Side effects already completed (e.g. channel messages sent or console output) are not undone.

### Per-task managed-memory budget (experimental)

* `multitasks.setMemoryLimit(id, bytes)` is main-only and must be called before start. Zero (default) disables accounting.
* `multitasks.memoryUsage(id)` and `multitasks.memoryPeak(id)` report the most recent estimate and observed peak in bytes. Zero for unlimited tasks. On a failure, the last usage can be the estimated partial graph or the rejected allocation request; it is not measured RSS.
* At worker checkpoints (and before call/after result), reachable/live GC-managed scopes, containers and scalar values are traversed without materializing packed data; aliases and immutable COW backing are counted only once per task. Shared payload is charged independently to each task; the estimate uses stored capacity for packed buffers and approximate wrapper/hash/scope overhead. Large managed allocations such as list/string repetition also have an early single-request size check.
* Exceeding the budget fails the task with a memory-limit error and cannot be handled by the language's ordinary exception handlers. Other workers and the parent continue.
* This is deliberately not a physical RAM cap or security sandbox. Code, stack, thread allocations, module internals, transfer staging, temporary native buffers, optimized register temporaries and allocation overhead are not fully counted. A temporary allocation or allocation between checkpoints may exceed the configured budget; an OS allocation failure is still possible. Packed arithmetic runs are charged at their compressed storage size. Use process-level limits for a physical-memory guarantee.

# Worker Runtime reuse

A pool thread retains its own Runtime shell. Each task receives fresh root and module scopes, independent snapshots/results, new resource timing counters, zero execution counters, fresh RNG entropy, and a reset task identity and garbage collector. Only audited builtin and Math/Console/time/random native function templates are cached; fresh scalar values are created from the Math templates. Package extensions and rescon/multitasks callbacks are constructed for each task. Task data, scopes, module state, native DLL references, errors and previous RNG state are not retained. The bounded cache is thread-local and disappears at pool teardown.

Set `LUMINO_MULTITASKS_RUNTIME_REUSE=0` to construct a fresh Runtime per task (same thread pool). This diagnostic setting lets benchmark comparisons isolate Runtime reuse from thread creation.

Running with `LUMINO_MULTITASKS_POOL_SIZE=1`, test `runtime-reuse-tests/isolation.lmno` with both `LUMINO_VM=0` and `LUMINO_VM=1`, and both reuse settings. Compare throughput with `python3 runtime-reuse-tests/compare.py /path/to/lumino result-directory`; the benchmark measures 7 paired repetitions in both VM modes with one pool thread.
