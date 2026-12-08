# Running an upstream ARM core inside Space

This probe builds [S5LBox's MIT-licensed ARM1176 interpreter](https://github.com/j0shua-SYSON/S5LBox/tree/e2da92f6c8a97bf5a2dec72fc3378e46fc721fc5/core/src/arm) into an x86_64 user executable. QEMU boots **x86_64 Space**; Space's existing linked Mach-O loader runs the probe at CPL3. ARM instructions are interpreted by S5LBox inside that process, not by a host-side ARM emulator. The SDK supplies headers and link stubs at build time, not a runtime or an Apple kernel. The builder writes the upstream license beside the executable; keep them together.

`runner.macho <guest-file>` reads a call vector from the guest filesystem. Its header is seven little-endian 32-bit words: region count, entry address (low bit selects Thumb), initial r0, r1, r2, instruction budget and aligned result offset in data. Next comes one 4 KiB page of input data, then the regions. Each region has three 32-bit words (guest address, byte count, permissions: 1 for read, 5 for read/execute) followed by its bytes. They must not overlap. Returning to `0xffff0000` prints r0 and the selected data word.

Only executable regions can be fetched. The data page at `0x100000` and stack at `0x200000` are writable, not executable. Each invocation starts in ARM user mode and allows at most 16,384 steps. A denied memory access ends the process; an exception or change out of user mode ends execution before another instruction. The CPU does not install exception handlers, enable floating point, emulate devices or resolve imports.

For Objective-C calls the harness supplies a cell and binds the release's `_objc_msgSend` lazy pointer to a [guest ARM routine](../../services/darwin-armv6-msgsend.S). The CPU executes the release stub and the routine as ordinary ARM code. The routine follows the object's class pointer, compares selector names in that class's original method list, and tail-calls the matching implementation with the original arguments. It supports direct instance methods with the legacy metadata layout, not class realization, superclass lookup, categories or forwarding. This is a method-call test; it does not invoke the app's entry point or simulate a UI event.

## Ordinary launch

The builder also produces `arm1176-v1.translator` for boot record 45. Its eight-byte `SPARMv1\0` header frames an x86_64 Mach-O. Record 20 holds the ARM executable selected for `darwinrun`, not the translator or a vector. This build reads only record 20 through the activation-scoped copy trap; it never opens an argument as a pathname. It marshals the shell arguments, empty environment and selected `executable_path=` string into a 32-bit guest stack.

The [loader](../../services/darwin-armv6-macho.c) recognizes preferred-address, little-endian ARMv6 Mach-O with an A32 `LC_UNIXTHREAD` entry. It reads each undefined symbol's library ordinal. The runner resolves the **install name and symbol together**, including for lazy/non-lazy pointer slots and external, non-PC-relative long `ARM_RELOC_VANILLA` fixups. It writes guest addresses only to validated writable targets. External data references retain their in-place addend, which must stay inside the exported object. Unresolved references stop launch before entry; the runner does not patch stubs or invoke the host's libraries.

`libSystem.B.dylib` supplies `__exit`, ARM `memset`, and one writable 32-bit `errno` for this single-threaded process. `libobjc.A.dylib` supplies the limited direct-method `_objc_msgSend` described above. The [fixture](dynamic-exit.S) wraps Clang-compiled iPhone ARMv6 code in a classic executable because current LLD does not link ARM32 Mach-O. The [ordinal client](ordinal-client.c) fills two bytes at a relocated `errno+1`, checks the word through the non-lazy `errno` slot, and sends a message to an instance whose method consumes both its field and an argument. Ordinary launches exit 40, 56 with two extra arguments, and 40 on a fresh launch. Clearing the relocation addend makes the same client exit 1; assigning the send to libSystem refuses entry.

For unchanged Sudoku, preflight resolves **11 of 108 reference records**: the stubs and slots for `___keymgr_dwarf2_register_sections`, `_atexit`, `_exit`, `_memset` and `_objc_msgSend`, and the `_errno` slot. The first unresolved reference is `_UIApplicationMain` at `0x5db4`, ordinal 3 (`/System/Library/Frameworks/UIKit.framework/UIKit`). This is binding order, not an observed call. No release code executes and none of its 36 external relocations are applied.

### Process termination

Darwin prefixes C link names with an underscore. `_atexit` registers a guest function; `_exit` is C `exit`, which calls the registered functions newest first; `__exit` is C `_exit`, which skips them. The [guest ARM implementation](termination.c) keeps up to 32 pointers in a fresh RW/NX mapping per activation. Registration returns zero or, if full, `-1` with `errno == ENOMEM` and the pending list unchanged. Normal exit pops each pointer before calling it, so a newly registered handler runs next. If all handlers return, the original status reaches the existing exit syscall veneer. There is no host callback, stdio flush implementation, C++ finalizer or dyld unload operation in this profile.

The [historical CRT](https://github.com/NickThePowerful/iphone-dev/blob/f3ba993a2e2eb80bc51c84fee5bccdf209a60697/csu/crt.c#L216-L230) registers a non-null dyld module terminator and calls `exit(main(...))`. Sudoku's call to `atexit` is conditional at `0x2464`; the call to `main` at `0x2488` is followed by `exit` at `0x248c`. A raw `LC_UNIXTHREAD` entry is not `main`; its return address is not synthesized into `exit`.

The [test CRT](termination-client.S) calls a [compiled main and handlers](termination-client.c). In separate A32 and Thumb binaries, a guest handler registers another handler while draining the list. Guest memory records the order `2,3,1`; the final handler observes it and calls `_exit`, yielding 231 on main return and 232 on explicit exit. Other paths let every handler return (statuses 41 and 58), or call `_exit` directly (73). A fresh launch can register 32 handlers even immediately after a raw exit discarded 32 pending ones. A 33rd registration fails without disturbing the first 32. Calling a handler in writable guest data is denied by the ordinary instruction-fetch check.

### Live-image registration

The [iPhone toolchain CRT](https://github.com/NickThePowerful/iphone-dev/blob/f3ba993a2e2eb80bc51c84fee5bccdf209a60697/csu/crt.c#L173-L203) calls keymgr without passing a section or address. In Sudoku the call is at `0x2430`; the preceding 220 bytes of `__start` match the toolchain's `crt1.o`. [Apple keymgr-16](https://github.com/apple-oss-distributions/keymgr/blob/7b8a7785f48f807de6195e1f04ccfb64caeda09b/keymgr.c#L765-L771) installs dyld hooks from the exported function. [Keymgr-18](https://github.com/apple-oss-distributions/keymgr/blob/adea87d26a31162bbf92dba8b94c4bef1b0c3815/keymgr.c#L780-L794) installs them from libSystem initialization and keeps the export for compatibility. Neither identifies which code shipped in ARM libSystem 94.0.0.

Space implements the observable case of **one main executable at its preferred address**. When the client needs these APIs, the runner maps the validated Mach header and load commands read-only, plus a read-only dyld entry containing the header address and zero slide. The [guest ARM provider](live-images.c) registers the image before the program's entry. Its writable key 301 holds the 40-byte GCC3 live-image record. Repeated registration preserves the record, including fields modified by the consumer. The provider's ARM code and key table live inside the translator process; process teardown discards both on exit or denial. There is no global registry to clean up in the kernel.

The [compiled client](live-client.c) locks key 301 before the explicit compatibility call, checks the Mach header against dyld's public lookup, modifies the record, and checks its identity after two calls. Registering an add hook invokes actual guest code for the resident image. `getsectdatafromheader` returns the original section extent, not a fabricated unwind record. One fixture checks an actual `__TEXT,__eh_frame` CIE and FDE covering that callback; the other checks a null pointer and zero size when the section is absent. The fixtures exit 91 and 61 respectively, or 92 and 62 with another argument. Writing to or executing the header is denied.

Only the main image is enumerable; veneers are not Mach-O dylibs. There is no `dlopen`, `dlclose`, live image removal, or remove-hook import. Process exit is not a dyld unload notification. The supported key APIs are single-threaded, with 16 bounded entries, not pthread locks or a general exception runtime. Neither this lookup nor the Sudoku import proves exception unwinding or UIKit startup.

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
python3 scripts/check-arm1176-macho.py --runner "$out/runner.macho" --translator "$out/arm1176-v1.translator" \
  --kernel "$out/kernel.bin" --libsystem "$out/libsystem.bin" --sudoku "$SUDOKU_APP/Sudoku" --build-dir "$out/dynamic"
```

Pass `--iphone-sdk "$IPHONE_SDK"` to `check-arm1176-macho.py` to compile the termination clients against the SDK's `stdlib.h` and `unistd.h` (verified with iPhoneOS 9.3 headers and an ARMv6 iOS 2.0 target). Without that option the same functions use freestanding declarations. No Apple runtime is linked into the translator. Neither the original app nor a snapshot of its code or data is redistributed here.
