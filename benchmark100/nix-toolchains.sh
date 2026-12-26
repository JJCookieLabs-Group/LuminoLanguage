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
    if [[ -d "$out/bin" ]]; then
      echo "$out/bin" >> "$GITHUB_PATH"
      # Direct alias only within the installed language package's bin.
      for bin in "$out/bin/$cmd" "$out/bin/"*; do
        if [[ -x "$bin" && -f "$bin" ]]; then
          echo "NIX_INSTALLED $cmd $p $out"
          case "$cmd" in
            ijconsole) [[ -x "$out/bin/jconsole" ]] && ln -sf "$out/bin/jconsole" "$toolbin/ijconsole" ;;
            BQN) [[ -x "$out/bin/bqn" ]] && ln -sf "$out/bin/bqn" "$toolbin/BQN" ;;
            red-cli) [[ -x "$out/bin/red" ]] && ln -sf "$out/bin/red" "$toolbin/red-cli" ;;
          esac
          return 0
        fi
      done
    fi
  done
  echo "NIX_UNAVAILABLE $cmd"
}
# The installed default apt toolchains for other languages are untouched.
get odin odin
get chpl chapel
get ponyc ponyc
get mmc mercury
get apl apl gnuapl
get ijconsole j-language j
get BQN cbqn
get k kona ngn-k
get factor factor-lang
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
echo "$toolbin" >> "$GITHUB_PATH"
