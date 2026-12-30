#!/usr/bin/env bash
# Feed deterministic RX descriptors to the standard kernel without a host TCP peer.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/kernel"
ln -s "$root"/{components,protocol,services,ui,assets} "$work/"
sed 's/^  runtime-hub-early-init(port)$/  stream-probe(port)/' "$root/kernel/kernel-root.in" > "$work/kernel/stream.in"
cat "$root/scripts/tcp-stream.in" >> "$work/kernel/stream.in"
nasm -f bin "$root/boot/multiboot.asm" -o "$work/trampoline.bin"
"${IN:?set IN to the source-built compiler}" compile --path "$work/kernel/stream.in" \
  --entry kernel-entry --emit boot --trampoline "$work/trampoline.bin" --target native \
  --target-triple x86_64-unknown-none --linkage static-lib --out "$work/kernel.bin"
rc=0
timeout 20 qemu-system-x86_64 -kernel "$work/kernel.bin" -m 256M -display none \
  -device isa-debug-exit,iobase=0xf4 -serial stdio -no-reboot > "$work/serial" || rc=$?
cat "$work/serial"
[[ $rc == 1 ]] && grep -qF 'tcp stream: PASS' "$work/serial" || exit 1
