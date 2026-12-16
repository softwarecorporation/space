# bzip2 reader

- Keep the `FILE` caller-owned. Closing either reader must leave the other usable; return `BZ_MEM_ERROR` on a third open or exhausted workspace.
- Set `BZIP2_DIR` to the [pinned Git checkout](README.md) for the foreign syscall check. The build archives the commit, not local decoder edits.
