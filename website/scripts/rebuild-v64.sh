#!/usr/bin/env sh
# Manual only. Supply a new output directory; static builds use public/v64.
# Reference tools: Bun 1.4.0, rustup Rust 1.98.1 with wasm32-unknown-unknown,
# clang 20.1.8, Node 22.23.1, Python 3, GNU make, git and shasum.
set -eu

out=${1:?usage: rebuild-v64.sh NEW_OUTPUT_DIRECTORY}
rev=c394574477b57eadfc859f593b4aecb08fa37cb6
src=https://github.com/portlandhodl/v86_64.git
work=$(mktemp -d "${TMPDIR:-/tmp}/space-v64.XXXXXXXX")
trap 'rm -rf "$work"' EXIT

cargo=$(rustup which cargo)
PATH="${cargo%/*}:${LLVM_BIN:-/opt/homebrew/opt/llvm@20/bin}:$PATH"
git init -q "$work/src"
git -C "$work/src" fetch --depth=1 "$src" "$rev"
git -C "$work/src" checkout -q --detach "$rev"
make -C "$work/src" -j4 build/v86.wasm WASM_OPT=false STRIP_DEBUG=true
bun build "$work/src/src/browser/starter.js" --target browser --external perf_hooks \
  --external '*capstone-x86.min.js' --external '*libwabt.cjs' --define DEBUG=false \
  --minify --outfile "$work/raw.mjs"
# Replace the absolute build path Bun embeds for the non-browser fallback.
LC_ALL=C sed 's|var __dirname="[^"]*/src/browser"|var __dirname="/v64"|' \
  "$work/raw.mjs" > "$work/src/build/libv86.mjs"

(
  cd "$work/src/build"
  shasum -a 256 -c <<'SHA256'
f712f37b0d2a99c9ae90e0d0551df4467968c04a01a7a4c786cdf42a1e4d3fa7  libv86.mjs
10434404df6fc49c536b26474b0606869d3942f71e466a5980c6309a1449eb0f  v86.wasm
SHA256
)
mkdir "$out"
cp "$work/src/build/libv86.mjs" "$work/src/build/v86.wasm" "$out/"
