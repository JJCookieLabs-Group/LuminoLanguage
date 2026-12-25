# Lumino Language 2.6.0 (preview)

A small, platform-neutral Visual Studio Code extension for `.lmno` files:

- TextMate syntax highlighting and language configuration.
- Basic keyword, module and identifier autocomplete.
- A source debugger (launch, breakpoints, stepping, stack/frame and variable inspection) using a separately installed Lumino engine with 2.6.0 debugger support.

**No Lumino executable, LPM, DLLs, SDK, package manager or toolchain is bundled.** This extension does not edit PATH, run packages, or perform automatic syntax checks.

## Icons

The language selector and extension use the transparent flame. To use the separate document icon for `.lmno` files in Explorer, editor tabs and Quick Open, select **Preferences: File Icon Theme → Lumino Files (.lmno)**. This optional theme uses generic icons for other files, and does not change your chosen theme automatically.

## Debugging

1. Install a Lumino runtime that supports the new debugger independently.
2. Ensure `lumino` is available on PATH, or set `lumino.executablePath` in VS Code to the executable's absolute path.
3. Open a trusted workspace and a saved `.lmno` file. In Run and Debug, select **Lumino**, or create a `.vscode/launch.json` with:

```json
{
  "version": "0.2.0",
  "configurations": [{
    "type": "lumino",
    "request": "launch",
    "name": "Debug current Lumino file",
    "program": "${file}",
    "stopOnEntry": false
  }]
}
```

Set breakpoints in the editor gutter and press F5. Optionally set `cwd` to the working directory. Coloration and completion do not need a runtime and work in untrusted workspaces; debugging requires trust. Remote workspace installations use the runtime installed on that remote host.
