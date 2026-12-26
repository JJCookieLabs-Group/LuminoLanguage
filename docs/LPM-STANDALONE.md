# LPM 0.3.1 – independent package manager

The package manager is independently versioned and can be installed beside an
existing Lumino 2.6.x runtime. It reads the exact sibling runtime version for
version-aware package resolution; the runtime executable, its DLLs, external
packages and PATH are not changed by the updater. Native package ABI rules
remain in force. The loader still enforces the exact native ABI at runtime.

The scripts are published on the independent branch. Windows x64:

```powershell
curl.exe --fail --location "https://raw.githubusercontent.com/JJCookieLabs-Group/LuminoLanguage/lpm-independent-0.3.1/scripts/install-lpm.ps1" --output "$env:TEMP\install-lpm.ps1"
if ($LASTEXITCODE -eq 0) { powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$env:TEMP\install-lpm.ps1" }
lpm --version
lpm --runtime-version
```

Choose another runtime installation using `-InstallRoot C:\Path\To\Lumino`.
The updater checks the SHA-256, verifies the staged LPM against the real sibling
runtime, atomically replaces lpm.exe and restores its previous bytes if
verification fails. In offline mode, supply the independently obtained trusted
executable and its SHA-256 via `-OfflineExe` and `-OfflineSha256`. The online
download is pinned to one commit for both binary and checksum.

Run `lpm --native-abi` to see the LPM build's ABI token, not a dynamic ABI
query of the runtime. Old Lumino builds don't expose a native-ABI CLI query;
native packages must also match the runtime loader. Do not mix DLLs built for
different native ABIs. The installer refuses a missing or non-2.6.x runtime.

A stale installed archive can be listed/uninstalled and updated to a compatible
version. `lpm verify` still checks compatibility; incoming packages still
undergo hash, platform, ABI and runtime-range checks.
