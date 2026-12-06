#!/usr/bin/env bash
set -eu
cd -- "$(dirname -- "$0")"
g++ -std=c++17 -O2 -pthread lumino.cpp -o lumino-linux
./lumino-linux --version
