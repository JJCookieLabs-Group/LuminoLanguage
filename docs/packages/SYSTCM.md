# systcm — System Command Module (Lumino 2.6.2)
Native integrated module. No LPM installation, external DLL, Python or
changes to the global working directory are needed.

~~~lumino
addm //systcm,Console//
#[systcm,Console]#.init()
var result:(dct)=systcm.run("echo Hello Lumino")
Console.println(result["stdout"])
Console.println(result["code"])
~~~

- `run(command, timeout_ms=30000, cwd="")`: explicit system shell. Uses
  cmd.exe on Windows or /bin/sh on Linux. `shell` and `cmd` are aliases.
- `exec(program, arguments, timeout_ms=30000, cwd="")`: starts an executable
  with a list or tuple of string arguments, without an implicit shell. Use this
  for arguments obtained from an input field, rather than concatenating shell
  commands. `execute` is an alias.
- `system(command, timeout_ms=30000, cwd="")`: same captured shell execution,
  prints captured stdout/stderr after completion, returns the exit code.
- `available()`: TRUE on Windows/Linux, FALSE in the browser WASM runtime.
  Browser execution throws a clear error; ordinary scripts are unaffected.

`run` and `exec` return a dictionary:

| Key | Type | Meaning |
|---|---|---|
| code | int | Process exit code; 124 on timeout |
| stdout | string | Captured standard output |
| stderr | string | Captured standard error |
| timed_out | bool | Whether timeout cleanup was requested |
| truncated | bool | At least one output exceeded its cap |
| stdout_truncated / stderr_truncated | bool | Which stream was truncated |
| elapsed_ms | float | Wall time in milliseconds |

Commands are synchronous and noninteractive; stdin is closed (EOF).
Timeout is 1–600000 milliseconds. Each stream has an 8 MiB capture cap;
excess output is drained without storing it. A UTF-8 scalar cut by the
cap is removed rather than returned as an incomplete character. Linux starts a private
process group, Windows starts a Job Object, and timeout asks the OS to
terminate the spawned group. Remaining processes in the owned group/job
are also terminated on normal completion, even if they closed capture pipes.
A child that deliberately escapes the process group is outside this guarantee.
An explicit relative executable path is resolved from the specified child cwd.
Child working directory is optional and never
changes Lumino's own cwd. Launch failures and invalid inputs throw a
LuminoError. A nonzero process exit code is returned normally.
Windows preserves valid UTF-8 output and otherwise converts the OEM code page;
for deterministic Unicode output, configure the child to emit UTF-8.

Use only commands that you intend to run. The module executes with the
current user's permissions and is not a security sandbox.

## C-like native memory

A base pointer is an **opaque integer handle**, not a raw machine address.
`ptrAdd` creates a tuple containing the allocation handle and byte offset.
These pointers are checked on every use. The module does not permit reading
or writing arbitrary addresses, other processes, or freed allocations.

~~~lumino
addm //systcm,Console//
#[systcm,Console]#.init()
var p:(int)=systcm.malloc(16)
systcm.store32(p,42)
var q:(tuple)=systcm.ptrAdd(p,4)
systcm.storeF32(q,3.5)
Console.println(systcm.load32(p), " ", systcm.loadF32(q))
systcm.free(p)
~~~

- `malloc(size)` / `alloc(size)`, `calloc(count,size)` allocate zero-filled
  memory (uninitialized memory is intentionally not exposed).
- `realloc(p,size)` preserves existing bytes and zero-extends; it returns a
  NEW base handle and invalidates the old allocation and all its pointers.
  `free(p)` accepts only the base pointer. Both reject stale pointers.
- `memSize(p)` gives remaining accessible bytes; `memStats()` gives allocated
  bytes, allocation count and budget.
- `ptrAdd(p,signed_offset)` permits one-past-end pointer but it cannot be
  dereferenced. `ptrDiff(a,b)` is valid only inside the same allocation.
- `load8/16/32/64` or `loadU8/16/32/64` return unsigned integers.
  `loadI8/16/32/64` return signed two's-complement integers. `store8/16/32/64`
  accepts signed negative or unsigned positive values representable in that
  width, otherwise raises an error. All use little-endian byte order.
- `loadF32/F64` and `storeF32/F64` read/write IEEE-754 floats.
- `memcpy(dest,src,n)` and `memmove(dest,src,n)` safely copy overlapping
  buffers; `memset(dest,byte,n)` fills a region.
- `readBytes(p,n)` returns bytes; `writeBytes(p,bytes_or_integer_list)` writes
  raw bytes. Native byte buffers are stored compactly (one byte per element);
legacy SDK access to boxed elements can materialize them on demand.
Transfers are limited to 1 MiB per call.
- `readString(p,n)` / `writeString(p,text)` read/write raw string bytes; no
  automatic NUL. `strlen(p)` measures bytes until the first zero terminator.
  `readCString(p)` / `writeCString(p,text)` use a bounded NUL terminator;
  embedded NUL or a missing terminator is an error.

Per module instance limits: 16 MiB per buffer, 64 MiB total, 1024 allocations.
An allocation is automatically released with its native module state.

## Owned asynchronous processes

- `spawn(program, argv, timeout_ms=30000, cwd="")` or
  `spawnShell(command, timeout_ms=30000, cwd="")` returns a job handle.
- `poll(id)` returns a dictionary with `state` and `done`, and upon completion
  `code` or `error`. `wait(id)` returns the captured process result.
- `cancel(id)` requests termination of that owned process group; it returns
  TRUE only for a newly requested cancellation. A canceled result has
  `cancelled=TRUE`, `code=125`. Normal timeout remains code 124.
- `release(id)` removes a completed job; `jobCount()` returns active and
  retained-completed jobs. Maximum eight retained jobs per module instance.
- `pid()` returns the current Lumino process identifier.
- The module cancels its own unfinished jobs on teardown. No API accepts an
  arbitrary foreign process ID for termination.

There are 54 public names, including aliases. Process APIs remain unavailable
in browser WASM; C-like memory operations are bounded native buffers.

## Practical native utilities

- `secureBytes(n)` and `secureHex(n)` use the operating system CSPRNG
  (Linux getrandom, Windows BCryptGenRandom). Request up to 1 MiB per call;
  appropriate for salts, random secrets, and identifiers.
- `secureInt(min,max)` samples an unbiased inclusive signed-64-bit integer.
  `uuid4()` generates a random RFC UUID version 4 string.
- `which(program)` returns a resolved executable path or VOID when absent
  (no shell execution).
- `atomicWrite(path,text_or_bytes)` writes a temporary file in the same
  directory, flushes it, and replaces the destination without a delete-first
  window. Returns a dictionary with `bytes`, `committed`, and
  `directory_synced`. On Linux it also attempts to persist the directory
  entry; Windows uses a write-through rename and reports directory_synced
  FALSE because directory fsync is unavailable. Symlink/directory destinations
  are refused. String data is limited to 16 MiB, byte sequences to 1 MiB.
  Linux new files use private mode 0600; an existing regular file's rwx
  permission bits are preserved. Filesystem/ACL behavior can differ by OS.
- `syncFile(path)` asks the OS to flush a regular file. It does not modify
  its content.
- `lockFile(path,timeout_ms=0)` obtains an exclusive advisory interprocess
  lock. Returns an opaque handle or VOID on contention; 0 means no waiting.
  `unlockFile(handle)` releases it and `lockCount()` returns held locks.
  Maximum 64 held locks per module. The lock file itself is deliberately
  retained after release so competing processes never lock two different
  file objects under the same name. All participants must cooperate.

These operations require the native OS (not browser WASM). There are now
**64 public names** (including aliases).


Path arguments preserve filesystem traversal through symbolic links, including
parent-directory components (`..`); atomic writes do not lexically collapse them.
