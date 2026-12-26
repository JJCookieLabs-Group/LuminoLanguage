#!/usr/bin/env bash
# Optional cache-only toolchains from the Nix distribution. No local builds
# or untrusted caches; bounded installation time per target.
set -u
command -v nix >/dev/null || exit 0
mkdir -p "$RUNNER_TEMP/bench100-tools"
toolbin="$RUNNER_TEMP/bench100-tools"
# Pin the resolved nixpkgs revision for this run and record it.
metadata=$(timeout 60 nix flake metadata --json nixpkgs 2>/dev/null) || exit 0
rev=$(jq -r '.locked.rev // empty' <<< "$metadata")
test -n "$rev" || exit 0
echo "NIXPKGS_REV $rev"
base="github:NixOS/nixpkgs/$rev"
# Build only with existing official Nix cache substitutions. A missing
# attribute or package never halts the remaining candidate installations.
get() {
  local cmd="$1"; shift
  local p out bin
  for p in "$@"; do
    echo "NIX_ATTEMPT $cmd $p"
    out=$(timeout 75 nix build --no-link --print-out-paths --option max-jobs 0 "$base#$p" 2>/dev/null | head -n1)
    if [[ -n "$out" && "$out" == /nix/store/* && -d "$out/bin" ]]; then
      echo "$out/bin" >> "$GITHUB_PATH"
      # Only accept explicitly identified executables from the package.
      local alternatives=("$cmd")
      case "$cmd" in
        ijconsole) alternatives+=(jconsole) ;;
        BQN) alternatives+=(bqn) ;;
        factor-lang) alternatives+=(factor) ;;
        red-cli) alternatives+=(red) ;;
        wren_cli) alternatives+=(wren) ;;
        godot) alternatives+=(godot4) ;;
      esac
      for bin in "${alternatives[@]}"; do
        if [[ -x "$out/bin/$bin" && -f "$out/bin/$bin" ]]; then
          echo "NIX_INSTALLED $cmd $p $out"
          # Some wrapper scripts use the executable directory; do not symlink
          # those wrappers into a different directory; exec the absolute path.
          if [[ "$bin" != "$cmd" ]]; then
            printf '#!/bin/sh\nexec "%s" "$@"\n' "$out/bin/$bin" > "$toolbin/$cmd"
            chmod +x "$toolbin/$cmd"
          fi
          return 0
        fi
      done
      echo "NIX_PACKAGE_NO_COMMAND $cmd $p $(ls "$out/bin" | tr '\n' ' ')"
    fi
  done
  echo "NIX_UNAVAILABLE $cmd"
}
# The installed default apt toolchains for other languages are untouched.
get odin odin
get v vlang
get chpl chapel
get ponyc ponyc
get mmc mercury
get apl apl gnuapl gnu-apl
get ijconsole j-language j
get BQN cbqn
get k kona ngn-k
get factor-lang factor-lang
get janet janet
get gst gnu-smalltalk
get fbc freebasic fbc
get unicon unicon
get snobol4 snobol4
get eui euphoria
get wren_cli wren-cli wren
get io io
get rebol rebol
get red-cli red
get lean lean4
get futhark futhark
get godot godot_4 godot
get hare hare
get gleam gleam
echo "$toolbin" >> "$GITHUB_PATH"
