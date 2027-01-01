# Lumino debugger (preview)

The extension uses an installed Lumino runtime that supports `--debug`. Set `lumino.executablePath` only if Lumino is not on PATH. Open a `.lmno` file, place a breakpoint, then press F5 and choose Lumino. The extension saves the matching dirty source file before launch. The debugger works in trusted workspaces only.

Example `.vscode/launch.json`:

```json
{"version":"0.2.0","configurations":[
 {"type":"lumino","request":"launch","name":"Debug current Lumino file","program":"${file}","stopOnEntry":true}
]}
```

Features: unconditional executable-line breakpoints in the launched main source, stop on entry, continue, step in/over/out, call stack, current-frame visible variable previews, standard output/error, and terminate/disconnect. The runtime confirms actual executable breakpoint locations; a pending or non-executable breakpoint is shown unverified. Breakpoint changes while running can take effect only at a subsequent stop.

Limitations: main interpreter and main source only (not imported modules or workers); no pause, attach, watch/expression evaluation, variable editing, conditional/log breakpoints, exception filters. Nested read-only values expand up to 32 entries per collection, five levels and 500 total values per stop. Older stack frames expose their own visible variables. The native debugger uses stdin for control, so interactive program input is unavailable in debug sessions. The Debug Console displays output but does not execute expressions. No runtime, LPM, SDK or PATH modifications are included in the VSIX.
