# OLCompile 0.1.0 — prototype Windows x64

Packager inspired by PyInstaller's one-file mode. OLCompile bundles the real Lumino 2.4.56 C++17 engine, DLLs and source code in a standalone EXE; it does not compile Lumino source into machine code.

Download the tested Windows artifact from the [OLCompile Actions runs](https://github.com/JJCookieLabs-Group/LuminoLanguage/actions?query=branch%3Aolcompile-0.1.0). Extract the complete OLCompile folder before using the packager.

```powershell
.\OLCompile.exe .\examples\hello.lmno --onefile
.\dist\hello.exe
```

Options: `--onefile` (default), `--name MyApp`, `--output PATH`, `--runtime PATH` (runtime directory or compiled venv), `--add-module FILE.lmno`, `--add-data SOURCE=DEST`, `--add-package NAME`, `--no-check`, `--help`, `--version`.

Modules and data must be explicitly declared; automatic import discovery is not implemented. The executable verifies the embedded archive's SHA-256, extracts into a temporary directory, runs the original Lumino engine, forwards console input/output and exit code, and cleans up on normal termination. Forced termination can leave temporary files. Files written inside the extracted program directory are temporary. Use a persistent location, such as `OS.getenv("OLCOMPILE_APP_DIR")`, when needed. `OLCOMPILE_START_DIR` and `OLCOMPILE_BUNDLE_DIR` are also available. Program arguments are not forwarded in this version.

The payload limit is 512 MiB / 10,000 files. Output does not overwrite existing files; a filesystem supporting hard links (e.g. NTFS) is required. This is not a sandbox or source-code protection. The unsigned executables may trigger Windows reputation warnings; verify provenance instead of disabling protections. Other runtime versions, native third-party plugins and non-ASCII Windows paths are not validated.

## Build and provenance

The original Go 1.23.2 source is preserved byte for byte from the OLCompile 0.1.0 archive. Standard library only.

```powershell
go build -trimpath -ldflags="-s -w" -o OLCompile.exe source/main.go
```

The default runtime is the original Windows artifact 16460669933, from run 48657806304, source commit 82672f4e4688ee041e604c45c2f466185a5ed8bf. The workflow verifies hashes before use and tests the resulting standalone executable before uploading the distribution. If the historical artifact expires, obtain or rebuild a compatible runtime manually. Place its lumino.exe, runtime DLLs and packages/int beside the packager under runtime/. Verify the applicable dependency licenses before public redistribution.

The native 2.4.56 branch is unchanged. This branch is an independent packaging prototype.
