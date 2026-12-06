# LPM 0.1.0-dev1

Native C++17 package manager for Lumino 2.3-dev1 and dev2 (package manifest compatibility stays 2.3-dev1). The source registry will live at https://github.com/LuminoLanguage/LuminoPackageRegistry (public, branch `main`). Until it is published, set `LPM_REGISTRY` to the extracted local registry directory. No Python is required. Windows uses system WinHTTP and BCrypt; Linux links libcurl and OpenSSL.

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

`LUMINO_HOME` overrides the shared storage location. By default: `%LOCALAPPDATA%/Lumino` (Windows), `$XDG_DATA_HOME/lumino` or `~/.local/share/lumino` (Linux). Each installed package is stored as `packages/NAME/NAME.lmno`, `package.lmpkg`, and `sha256`. One active version per module. Project-local modules take precedence over installed modules. Use the same `LUMINO_HOME` for both executables.

## Create a package

Run `lpm init myModule`, enter the directory, edit `myModule.lmno` and `package.json`, then `lpm build`. The manifest must include `format: lmpkg-1`, `name`, `version` (three numeric components), and `lumino: 2.3-dev1`. Optional `dependencies` maps names to exact versions. Build incorporates the source as a JSON string and prints its SHA-256. A `.lmpkg` is JSON, not ZIP, in this preview.

Publish manually with a reviewed pull request to the registry: add `packages/NAME/VERSION.lmpkg`, add the version/hash to `registry.json`, update the latest version only if desired. Hash the exact bytes, not a parsed representation. `.gitattributes` prevents newline conversion of package files. Never overwrite an existing published version. No login or token handling is implemented.

## Safety and limitations

Remote package bytes are checked against the trusted registry's SHA-256 before installation. HTTPS uses default certificate validation, no redirects, bounded responses. The registry itself is trusted, not independently signed. Local package installation is explicit and not authenticated by a registry. No install scripts or DLLs are executed; installed Lumino source runs only when imported/executed, with the user's permissions. Review packages before use. Source names, versions, compatibility and dependency graphs are validated; dependency conflicts and cycles are rejected. Each package replacement uses staging and rollback on rename failure. Multi-package installation is not an all-or-nothing transaction and concurrent LPM invocations are not supported. No dependency version ranges, project lockfiles, cache, ZIP extraction, native plugins or automatic publish in this preview. `lumWebsite` is built into the dev2 native engine and is not an installable LPM package.
