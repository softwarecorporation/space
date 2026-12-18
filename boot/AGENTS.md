# CPU handoff

- `multiboot.asm` starts the x86-64 kernel. Keep the 4096-byte trampoline and the selected entry ABI aligned with the compiler.
- For x86-64 changes run `scripts/check-qemu-boot.sh` from a fresh build without `KERNEL_BIN`, then `scripts/check-boot-data-reservation.py --in "$IN"`.
