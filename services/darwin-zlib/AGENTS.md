# zlib provider

- Keep the image RX-only. Honor stream allocator callbacks, including AppKit's bounded arena, and use guest libSystem for default allocation.
- Follow the [build and image check](README.md) with `ZLIB_DIR` set. Use the foreign syscall check for inflation; `check-image.py` covers version and checksums only.
