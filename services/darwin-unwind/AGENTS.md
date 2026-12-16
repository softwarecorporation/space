# Guest unwinder

- Use `LIBUNWIND_DIR` with the [verified source release](README.md). Keep upstream adaptations in `guest.patch` and Objective-C catch policy in `objc-eh.c`.
- Preserve separate main and worker catch chains across rethrows. Run `python3 services/darwin-unwind/test/check-worker.py "$work/unwind.bin" "$work"` on x86-64 Linux after building. The host switches contexts in this test, not Space.
