> Lumino 2.5.0 retains the RC5 HPE private ABI identifier; matching SDK, platform and compiler dependencies are required. The following historical SDK notes describe the native-module interface.

# Native modules — experimental SDK

Lumino 2.3-dev3 can load a DLL on Windows or an SO on Linux after LPM installs it into the shared packages directory. `lumWebsite` is the reference implementation. A native package is not embedded in the interpreter. It is loaded when initialized or selectively imported; library handles remain loaded until process exit.

The preview ABI shares C++ objects, not a stable C ABI. Build against the exact engine headers, GCC version, Boost version, libstdc++ version, architecture and standard library ABI. Windows ships shared GCC runtime DLLs beside lumino.exe; keep them together. Future SDK versions may break binary compatibility. macOS is not supported by this preview.

Export the four symbols from `native_module.hpp` as in `website_plugin.cpp`: `lumino_native_abi`, `lumino_native_name`, `lumino_native_open`, `lumino_native_close`. A module supplies `NativeModule::functions` (Lumino callable values) and optionally keeps state in `lifetime`. The host invokes Lumino callbacks through `NativeHost::invoke`. The current parser's web blocks and named button callbacks are specifically for lumWebsite; general plug-ins can expose ordinary functions. No stable external API for arbitrary parser extensions yet.

Build a library, then write `package.json` with `format: lmpkg-2`, `name: NAME`, `version: 1.0.0` and optional exact-version dependencies. Run `lpm build` in the same folder as NAME.dll or NAME.so. The output is NAME-VERSION-PLATFORM.lmpkg. Install with `lpm install FILE.lmpkg` or from a registry containing the platform variant. The package manifest and hash are checked; a local hash is checked before loading the library. A matching hash does not establish trust. Native code can access the operating system as the current user, and the loader cannot sandbox it or safely unload it. Do not install untrusted DLLs.
