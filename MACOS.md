# Lumino 2.6.2 macOS port

Native C++23 runtime, separate from the Windows/Linux stable binaries.
CI targets macOS 15 (Apple Silicon arm64 and Intel x86-64). The archive
preserves the current 2.6.2 package layout; persistent LMC is not implemented
by this port. Native modules use a separate macOS ABI and .dylib suffix.
Available RAM is an estimate based on Mach free and inactive pages.

Build from source:

```sh
brew install boost curl openssl@3 ninja pkg-config
export PKG_CONFIG_PATH="$(brew --prefix curl)/lib/pkgconfig:$(brew --prefix openssl@3)/lib/pkgconfig"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DCMAKE_PREFIX_PATH="$(brew --prefix boost)"
cmake --build build --parallel 1
ctest --test-dir build --output-on-failure
cmake --install build --prefix dist
```

CI bundles non-system dylibs and uses ad-hoc signing for Apple Silicon; no
Developer ID signature or Apple notarization is provided. Keep the extracted
directory intact. Run `./lumino --version` and `./lpm --version` from it.
