# v86 images

- Use `bun run build:kernel` from `website/` for `build-space-v86-32.sh`. Preserve the 4096-byte NASM trampoline check and the `i386-unknown-none` target for `kernel/v86-kernel.in`.
- Set `INAUGURATION_DIR` to the compiler checkout and rebuild its release binary after compiler changes. The script only builds it if missing.
- Both scripts overwrite the same image and build ID in `public/v86/`. Rebuild the 32-bit guest after experimenting with `build-space-v86.sh`; a separate `BUILD_DIR` only isolates intermediates.
