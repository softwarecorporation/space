# v86 images

- Use `bun run build:kernel` from `website/` to pack the x86_64 desktop in `public/v64/`.
- Set `INAUGURATION_DIR` to the compiler checkout and rebuild its release binary after compiler changes. The script only builds it if missing.
- Request the memory map only on the browser copy, after SCI packing.
