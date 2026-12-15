# Lumino Studio 1.0 — Windows x64 portable

A native C++17 Win32/RichEdit editor for Lumino 2.4.56. No Python, LGUI, browser or separate compiler required in the compiled distribution.

## Launch
Extract the complete ZIP into a writable folder and double-click LuminoStudio.exe. Keep lumino.exe, lpm.exe, packages/int and the runtime DLLs in the same folder. The editor sets LUMINO_HOME for child processes to its own distribution folder, so the bundled LPM uses packages/ext there. The LPM toolbar opens a terminal in this folder; type lpm install NAME. Packages are not installed into your other Lumino distribution.

- Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Shift+S: files
- Ctrl+F: find next (case sensitive)
- F4: check syntax; F5: run saved module; F6: stop process
- Shell: native Lumino interactive console, separately from output pane
- LPM: separate command prompt with bundled LPM and runtime on PATH
- View: adjust text size; normal native edit shortcuts, automatic indentation, four-space Tab.
- Drag a .lmno file onto the window to open it.

The integrated output panel captures stdout/stderr without a shell, and shows exit status. It closes stdin by design; for interactive programs use the separate shell and run the code there. File encoding is UTF-8, saves use LF, and the editor prompts before losing unsaved changes. Only run code that you trust: Lumino programs and packages are not sandboxed. The output is capped at 2 MiB. Color highlighting pauses for very large documents (over 180,000 UTF-16 units or 20,000 colored spans). It is lexical highlighting rather than a full parser or debugger. One document at a time; no breakpoints, autocomplete or line-number gutter yet. Runtime DLLs come from the matching UCRT64 toolchain.

## Source build
From the repository root in MSYS2 UCRT64:
```sh
g++ -std=c++17 -O2 -municode -mwindows tools/LuminoStudio/editor.cpp -o LuminoStudio.exe -lcomctl32 -lcomdlg32 -lgdi32 -luser32 -lshell32 -lole32
```
Build/install the 2.4.56 runtime using CMake and place the executable in the installed distribution. The workflow performs the build and smoke test. Run LuminoStudio.exe --self-test to verify RichEdit coloring, saving, syntax check and execution in the distribution.
