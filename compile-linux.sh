#!/usr/bin/env bash
set -eu
cd -- "$(dirname -- "$0")"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix dist
./dist/lumino --version
./dist/lpm --version
