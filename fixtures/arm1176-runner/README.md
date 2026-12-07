# Running an upstream ARM core inside Space

This probe builds [S5LBox's MIT-licensed ARM1176 interpreter](https://github.com/j0shua-SYSON/S5LBox/tree/e2da92f6c8a97bf5a2dec72fc3378e46fc721fc5/core/src/arm) into an x86_64 user executable. QEMU boots **x86_64 Space**; Space's existing linked Mach-O loader runs the probe at CPL3. ARM instructions are interpreted by S5LBox inside that process, not by a host-side ARM emulator. The SDK supplies headers and link stubs at build time, not a runtime or an Apple kernel. The builder writes the upstream license beside the executable; keep them together.

`runner.macho <guest-file>` reads a call vector from the guest filesystem. The little-endian header consists of nine 32-bit words: text address, text byte count, entry address (low bit selects Thumb), initial r0, r1, r2, return sentinel (`0xffff0000`), instruction budget, and aligned result offset in data. The header is followed by the original text bytes and one 4 KiB page of input data. A returned call prints r0 and the selected data word. The runner takes no host paths.

Only the supplied text can be fetched. The data page at `0x100000` and stack at `0x200000` are writable, not executable. Each invocation starts in ARM user mode and allows at most 16,384 steps. A denied memory access ends the process; an exception or change out of user mode ends execution before another instruction. The probe does not install exception handlers, enable floating point, emulate devices, or apply relocations. It exercises CPU execution, not Objective-C dispatch or application launch.

## Reproduce

With a checkout of S5LBox containing the pinned revision, Clang/LLD 19, a local macOS 10.12 SDK, the source-built Inauguration compiler, and the original iPhone Sudoku 1.0.2 executable:

```sh
out=$PWD/.amp/in/orb-backup/arm1176
bash fixtures/arm1176-runner/build.sh "$S5LBOX_DIR" "$MACOS_SDK" "$out"
bash scripts/select-kernel.sh "$out"
source scripts/darwin-providers.sh
build_darwin_providers "$out"
python3 scripts/check-arm1176-sudoku.py --runner "$out/runner.macho" --kernel "$out/kernel.bin" \
  --libsystem "$out/libsystem.bin" --sudoku "$SUDOKU_APP/Sudoku" --build-dir "$out/check"
```

This is optional verification. Neither the original app nor a snapshot of its code or data is redistributed here.
