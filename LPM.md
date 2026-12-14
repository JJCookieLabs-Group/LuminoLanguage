> 2.5.0-rc1: C++23 runtime, based on the 2.4.56 language. Historical version labels below describe the original documentation. Rebuild native extensions with the matching beta SDK and compiler.

# LPM 0.2.0-dev1 — Lumino 2.4.51 branch

Native C++17 package manager, also used in the Lumino 2.4.51 development branch. Legacy `lmpkg-1` manifests retain a `lumino: 2.3-dev1` compatibility field where documented; this does not mean the runtime is still the 2.3 release. The source registry will live at https://github.com/LuminoLanguage/LuminoPackageRegistry (public, branch `main`). Until it is published, set `LPM_REGISTRY` to the extracted local registry directory. No Python is required. Windows uses system WinHTTP and BCrypt; Linux links libcurl and OpenSSL.

## Try it locally (PowerShell)

```powershell
$env:LPM_REGISTRY = 'C:\path\to\LuminoPackageRegistry'
$env:LUMINO_HOME = "$env:LOCALAPPDATA\Lumino"
.\lpm.exe search
.\lpm.exe install lumGreeting
.\lpm.exe list
.\lpm.exe verify
```

The starter registry contains `lumUtils` and `lumGreeting`; installing the latter also installs its exact dependency `lumUtils@1.0.0`.

```lmno
addm //lumlan//
addm //lumGreeting//
lumlan.init()
lumGreeting.init()
lumGreeting.hello()
lumlan.cprint(lumGreeting.twice(21))
```

Save as `test.lmno` and use `./lumino.exe test.lmno`. Expect `Hello from LPM!` and `42`.

## Commands

`install NAME[@VERSION]`, `install FILE.lmpkg`, `uninstall NAME`, `update NAME`, `update --all`, `search [NAME]`, `info NAME`, `list`, `verify [NAME]`, `init NAME`, `build`, `--version`.

`LUMINO_HOME` overrides the shared storage location. A 2.4 installation with `packages/int` uses its executable directory by default; standalone development binaries retain the previous user-data root. Each installed external package is stored as `packages/ext/NAME/NAME.lmno`, `package.lmpkg`, and `sha256`. The external directory is empty on fresh installations. Reinstall legacy packages or migrate their verified directories manually; no automatic migration occurs. One active version per module. Project-local modules take precedence over installed modules. Use the same `LUMINO_HOME` for both executables.

## Create a package

Run `lpm init myModule`, enter the directory, edit `myModule.lmno` and `package.json`, then `lpm build`. The manifest must include `format: lmpkg-1`, `name`, `version` (three numeric components), and `lumino: 2.3-dev1`. Optional `dependencies` maps names to exact versions. Build incorporates the source as a JSON string and prints its SHA-256. A `.lmpkg` is JSON, not ZIP, in this preview.

Publish manually with a reviewed pull request to the registry: add `packages/NAME/VERSION.lmpkg`, add the version/hash to `registry.json`, update the latest version only if desired. Hash the exact bytes, not a parsed representation. `.gitattributes` prevents newline conversion of package files. Never overwrite an existing published version. No login or token handling is implemented.

## Safety and limitations

Remote package bytes are checked against the trusted registry's SHA-256 before installation. HTTPS uses default certificate validation, no redirects, bounded responses. The registry itself is trusted, not independently signed. Local package installation is explicit and not authenticated by a registry. No install scripts or DLLs are executed; installed Lumino source runs only when imported/executed, with the user's permissions. Review packages before use. Source names, versions, compatibility and dependency graphs are validated; dependency conflicts and cycles are rejected. Each package replacement uses staging and rollback on rename failure. Multi-package installation is not an all-or-nothing transaction and concurrent LPM invocations are not supported. No dependency version ranges, project lockfiles, cache, ZIP extraction, native plugins or automatic publish in this preview. `lumWebsite` is a separately installed matching native module in the 2.4.51 branch, **not** a built-in module.

## Native packages (lmpkg-2)

Native modules are platform-specific, unlike lmpkg-1 source packages. `lpm build` reads a `package.json` containing `format: lmpkg-2`, `name`, and `version`, and a matching NAME.dll/NAME.so next to it. It embeds the binary as base64 JSON and adds the platform, private ABI fingerprint, engine version, entry filename and binary SHA-256. The registry remains lpr-1; a native version has `platforms: {"windows-x64":{"sha256":"..."}}` (or linux-x64). The filename is VERSION-PLATFORM.lmpkg. The package and binary hashes are checked during install; the loader also checks the installed binary hash.

The full compiler/Boost/standard-library ABI must match. Native code is not sandboxed. Install only packages you trust. Registry checksums are not signatures. LPM still has one active version per module and no global transaction across multiple packages. Old lmpkg-1 packages remain installable. For this branch, the native plug-in ABI is **v5**; rebuild platform binaries against matching SDK/toolchain versions. See NATIVE-SDK.md.
