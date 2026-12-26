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
excess output is drained without storing it. Linux starts a private
process group, Windows starts a Job Object, and timeout asks the OS to
terminate the spawned group. Child working directory is optional and never
changes Lumino's own cwd. Launch failures and invalid inputs throw a
LuminoError. A nonzero process exit code is returned normally.
Windows preserves valid UTF-8 output and otherwise converts the OEM code page;
for deterministic Unicode output, configure the child to emit UTF-8.

Use only commands that you intend to run. The module executes with the
current user's permissions and is not a security sandbox.
