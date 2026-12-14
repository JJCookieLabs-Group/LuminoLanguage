# Third-party components

The Windows binaries are copied unchanged from the official Lumino CI artifact. They use libstdc++, libgcc and winpthreads from MSYS2 UCRT64. GCC runtime libraries are distributed under their applicable GPL and GCC Runtime Library Exception terms; winpthreads is part of mingw-w64 and has its own license notices. Source and license locations:

- GCC: https://gcc.gnu.org/ ; https://www.gnu.org/licenses/gcc-exception-3.1.html
- MSYS2 GCC package: https://packages.msys2.org/package/mingw-w64-ucrt-x86_64-gcc
- mingw-w64: https://www.mingw-w64.org/ ; https://packages.msys2.org/package/mingw-w64-ucrt-x86_64-libwinpthread
- Boost headers used by the engine/SDK: https://www.boost.org/LICENSE_1_0.txt

The source CI artifact does not contain a complete set of upstream license files. Verify and include the exact corresponding source/notice obligations before redistributing this preview publicly.
