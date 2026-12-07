# Running an upstream ARM core inside Space

This probe builds [S5LBox's MIT-licensed ARM1176 interpreter](https://github.com/j0shua-SYSON/S5LBox/tree/e2da92f6c8a97bf5a2dec72fc3378e46fc721fc5/core/src/arm) into an x86_64 user executable. QEMU boots **x86_64 Space**; Space's existing linked Mach-O loader runs the probe at CPL3. ARM instructions are interpreted by S5LBox inside that process, not by a host-side ARM emulator. The SDK supplies headers and link stubs at build time, not a runtime or an Apple kernel. The builder writes the upstream license beside the executable; keep them together.

`runner.macho <guest-file>` reads a call vector from the guest filesystem. Its header is seven little-endian 32-bit words: region count, entry address (low bit selects Thumb), initial r0, r1, r2, instruction budget and aligned result offset in data. Next comes one 4 KiB page of input data, then the regions. Each region has three 32-bit words (guest address, byte count, permissions: 1 for read, 5 for read/execute) followed by its bytes. They must not overlap. Returning to `0xffff0000` prints r0 and the selected data word.

Only executable regions can be fetched. The data page at `0x100000` and stack at `0x200000` are writable, not executable. Each invocation starts in ARM user mode and allows at most 16,384 steps. A denied memory access ends the process; an exception or change out of user mode ends execution before another instruction. The CPU does not install exception handlers, enable floating point, emulate devices or resolve imports.

For Objective-C calls the harness supplies a cell and binds the release's `_objc_msgSend` lazy pointer to a [guest ARM routine](../../services/darwin-armv6-msgsend.S). The CPU executes the release stub and the routine as ordinary ARM code. The routine follows the object's class pointer, compares selector names in that class's original method list, and tail-calls the matching implementation with the original arguments. It supports direct instance methods with the legacy metadata layout, not class realization, superclass lookup, categories or forwarding. This is a method-call test; it does not invoke the app's entry point or simulate a UI event.

## Reproduce

With a checkout of S5LBox containing the pinned revision, Clang/LLD 19, a local macOS 10.12 SDK, the source-built Inauguration compiler, and the original iPhone Sudoku 1.0.2 executable:

```sh
out=$PWD/.amp/in/orb-backup/arm1176
bash fixtures/arm1176-runner/build.sh "$S5LBOX_DIR" "$MACOS_SDK" "$out"
bash scripts/select-kernel.sh "$out"
source scripts/darwin-providers.sh
build_darwin_providers "$out"
python3 scripts/check-arm1176-sudoku.py --runner "$out/runner.macho" --kernel "$out/kernel.bin" \
  --libsystem "$out/libsystem.bin" --sudoku "$SUDOKU_APP/Sudoku" --msg-send "$out/msg-send.bin" --build-dir "$out/check"
```

This is optional verification. Neither the original app nor a snapshot of its code or data is redistributed here.
