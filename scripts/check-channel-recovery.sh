#!/usr/bin/env bash
# Run CPL3 timer and kernel channel workloads before services start.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/kernel"
ln -s "$root"/{components,protocol,services,ui,assets} "$work/"
sed 's/^  runtime-hub-early-init(port)$/  probe-guest(port)\n  probe-all(port)\n  race-all(port)/' "$root/kernel/kernel-root.in" > "$work/kernel/recovery.in"
cat "$root/scripts/"{channel-recovery,channel-timer,guest-timer}.in >> "$work/kernel/recovery.in"
"${NASM:-nasm}" -f bin "$root/boot/multiboot.asm" -o "$work/trampoline.bin"
"${IN:?set IN to the source-built compiler}" compile --path "$work/kernel/recovery.in" \
  --entry kernel-entry --emit boot --trampoline "$work/trampoline.bin" --target native \
  --target-triple x86_64-unknown-none --linkage static-lib --out "$work/kernel.bin"
rc=0
timeout 20 qemu-system-x86_64 -kernel "$work/kernel.bin" -m 512M -display none \
  -device isa-debug-exit,iobase=0xf4 -serial stdio -no-reboot > "$work/serial" || rc=$?
cat "$work/serial"
[[ $rc == 1 ]] || exit 1
grep -qF 'guest timer: PASS' "$work/serial"
grep -qF 'channel recovery: PASS' "$work/serial"
grep -qF 'channel timer: PASS' "$work/serial"
