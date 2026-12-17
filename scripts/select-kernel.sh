#!/usr/bin/env bash
# Print the selected kernel path; keep compiler diagnostics off stdout.
set -euo pipefail

if [ -n "${KERNEL_BIN:-}" ]; then
  [ -f "$KERNEL_BIN" ] || { echo "KERNEL_BIN not found: $KERNEL_BIN" >&2; exit 1; }
else
  build_dir=$1
  script_dir="$(cd "$(dirname "$0")" && pwd)"
  space_dir="$(dirname "$script_dir")"
  in=${IN:-}
  if [[ -z $in ]]; then
    source "$script_dir/inauguration-dir.sh"
    inaug_dir="$(inauguration_dir "$space_dir")"
    in="$inaug_dir/in-cli/target/release/in"
    [[ -x $in ]] || cargo build --release -q --manifest-path "$inaug_dir/in-cli/Cargo.toml" >&2
  fi
  mkdir -p "$build_dir"
  KERNEL_BIN="$build_dir/kernel.bin"
  "${NASM:-nasm}" -f bin "$space_dir/boot/multiboot.asm" -o "$build_dir/trampoline.bin" >&2
  [[ $(wc -c < "$build_dir/trampoline.bin") -eq 4096 ]] || { echo 'invalid trampoline size' >&2; exit 1; }
  "$in" compile --path "$space_dir/kernel/kernel-root.in" --entry kernel-entry --emit boot \
    --trampoline "$build_dir/trampoline.bin" --target native \
    --target-triple x86_64-unknown-none --linkage static-lib --out "$KERNEL_BIN" >&2
fi
printf '%s\n' "$KERNEL_BIN"
