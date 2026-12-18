# v86 images

- Use `bun run build:kernel` from `website/` for `build-space-v86-32.sh`. Preserve the 4096-byte NASM trampoline check and the `i386-unknown-none` target for `kernel/v86-kernel.in`.
- Set `INAUGURATION_DIR` to the compiler checkout and rebuild its release binary after compiler changes. The script only builds it if missing.
- Keep the i386 shell in `public/v86/` and the packed x86_64 desktop in `public/v64/`. Request the memory map only on the browser copy, after SCI packing.
