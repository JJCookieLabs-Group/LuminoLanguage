# Install Lumino + LPM on Windows x64

The standalone installer installs only the Windows x64 Lumino 2.6.0 runtime,
LPM, their required runtime DLLs and internal packages. The VS Code VSIX is
a separate platform-neutral artifact and is not installed here.

Once the `vsix` branch has successfully built and published its runtime
archive, run this from PowerShell:

```powershell
curl.exe --fail --location "https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/vsix/install-runtime.ps1" --output "$env:TEMP\install-runtime.ps1"; if ($LASTEXITCODE -eq 0) { powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$env:TEMP\install-runtime.ps1" }
```

The execution policy override applies only to the new PowerShell process. It
does not change system or user execution policy. You can inspect the downloaded
script before running it.

The installer resolves a single commit on the `vsix` branch and retrieves the
runtime ZIP and SHA-256 manifest from that same revision. It verifies the
archive hash, safely extracts to a temporary staged directory, checks both
executables, and installs under `%LOCALAPPDATA%\Lumino` without administrator
privileges. Existing external packages and other files in that directory
are preserved. The old installation is restored if the replacement fails.

It prepends the installation directory to the user PATH without duplicating
that entry. Close and reopen your terminal, then run:

```powershell
lumino --version
lpm --version
```

If you previously installed packages into a different custom runtime directory,
that directory is not deleted or migrated. An existing `LUMINO_HOME` setting
is not changed. For isolated tests, the installer also accepts `-NoPath`,
`-InstallRoot`, and an explicit local archive/checksum pair.
