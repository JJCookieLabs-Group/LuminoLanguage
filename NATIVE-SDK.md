> RC3 HPE: unchanged RC2 language, private ABI rc3-hpe. Rebuild native extensions.

> 2.5.0-rc2: C++23 runtime, based on the 2.4.56 language. Historical version labels below describe the original documentation. Rebuild native extensions with the matching RC2 SDK and compiler.

# Native modules — experimental SDK (Lumino 2.4.51 branch)

The Lumino 2.4.51 branch can load a DLL on Windows or an SO on Linux after LPM installs it into the shared packages directory. `lumWebsite` is the reference implementation. A native package is not embedded in the interpreter. It is loaded when initialized or selectively imported; library handles remain loaded until process exit.

The preview ABI shares C++ objects, not a stable C ABI. Build against the exact engine headers, GCC version, Boost version, libstdc++ version, architecture and standard library ABI. Windows ships shared GCC runtime DLLs beside lumino.exe; keep them together. Future SDK versions may break binary compatibility. macOS is not supported by this preview.

Export the four symbols from `native_module.hpp` as in `website_plugin.cpp`: `lumino_native_abi`, `lumino_native_name`, `lumino_native_open`, `lumino_native_close`. A module supplies `NativeModule::functions` (Lumino callable values) and optionally keeps state in `lifetime`. The host invokes Lumino callbacks through `NativeHost::invoke`. The current parser's web blocks and named button callbacks are specifically for lumWebsite; general plug-ins can expose ordinary functions. No stable external API for arbitrary parser extensions yet.

Build a library, then write `package.json` with `format: lmpkg-2`, `name: NAME`, `version: 1.0.0` and optional exact-version dependencies. Run `lpm build` in the same folder as NAME.dll or NAME.so. The output is NAME-VERSION-PLATFORM.lmpkg. Install with `lpm install FILE.lmpkg` or from a registry containing the platform variant. The package manifest and hash are checked; a local hash is checked before loading the library. A matching hash does not establish trust. Native code can access the operating system as the current user, and the loader cannot sandbox it or safely unload it. Do not install untrusted DLLs.

## 2.4.3 unified LVS migration

ABI is now lumino-private-4-lvs. Rebuild all native modules with the new SDK. The old Val aggregate is replaced by a tagged polymorphic Value (Val is only an alias). Use integer(), num(), text(), arr(), native(), val(), and accessors k(), i(), d(), b(), s(), a(), dict(), scope(), code(), parent(), fn(), z(), ready(). Integer payloads use int64_t or cpp_int. Existing language source is not required to change. Old ABI binaries are rejected by the loader. Do not copy the base Value directly: use clone().

## 2.4.4 full LVM

ABI lumino-private-5-lvm changes function/class storage from AST nodes to opaque compiled bytecode. Rebuild all native modules. Module metadata uses module_path() and native_path(). Invoke callbacks via NativeHost::invoke rather than inspecting internal code. Public source syntax remains unchanged.
