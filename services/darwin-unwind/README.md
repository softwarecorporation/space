# Guest Darwin libunwind

This is the Itanium Level 1 exception ABI from [LLVM libunwind 18.1.8](https://github.com/llvm/llvm-project/tree/llvmorg-18.1.8/libunwind), built as x86_64 guest code. Fetch the upstream release once; the build itself needs no network or writable source checkout:

```sh
work=.amp/in/orb-backup/unwind-engine
mkdir -p "$work"
archive=libunwind-18.1.8.src.tar.xz
curl -fL "https://github.com/llvm/llvm-project/releases/download/llvmorg-18.1.8/$archive" -o "$work/$archive"
echo "c31577d16978b0da0e472ef751f74893a5b459a7ea4a383b75f7ab93cf1e6877  $work/$archive" | sha256sum -c -
tar -xf "$work/$archive" -C "$work"
LIBUNWIND_DIR="$work/libunwind-18.1.8.src" bash scripts/build-darwin-unwind.sh "$work/unwind.bin"
```

The build checks the hashes of the copied source inputs before applying `guest.patch`. It compiles `UnwindLevel1.c`, `libunwind.cpp`, `UnwindRegistersSave.S` and `UnwindRegistersRestore.S`; uses Clang, x86_64 Linux C header declarations and GNU binutils; and does not link libc, libstdc++ or a host unwinder. The complete upstream `LICENSE.TXT` (Apache 2.0 with LLVM exceptions) is embedded in the image.

The guest loader supplies an RX mapping starting at `0x50123000`. The first page contains the `SPDYLIB1` directory and tail jumps into the unwinder and Objective-C exception routines. Its last eight bytes are the little-endian flat image byte count and `UNW2`. The older `UNW1` provides only the unwind API. The link rejects writable provider sections, dynamic linkage and images larger than 256 KiB.

`sections.cpp` consults the mapped libSystem directory for `__dyld_find_unwind_sections`. LLVM interprets the returned Mach-O compact unwind table or DWARF frame records in guest memory. For the provider's **own** text, the adapter supplies its private linked `.eh_frame` extent instead. This lets the first step leave `RaiseException` and `Resume`; the build checks both routines have frame records. No unwinding goes through a syscall. The cursor lives on the guest stack; the exception's two ABI-private words belong to the guest exception object. There is no writable provider mapping, FDE cache, heap or thread library.

`objc-eh.c` is a separate language personality linked into the same RX image. It reads Clang's x86_64 call-site and action tables and delegates typed catches to libobjc's `can_catch` slot. A throw retains its object and allocates a guest heap record. Rethrow reuses that record; the last catch releases the object and frees the record. See the [compiler-generated catch fixture](../../fixtures/darwin-objc-catch/).

Each execution context owns one catch-chain head in guest RW/NX memory. Main keeps the existing word at `0x6000fff0`. The single GCD2 worker uses the last eight bytes of the existing queue page (offset `0xff8`, VA `0x61010ff8`), outside the worker's downward-growing stack. The loader allocates the pages and clears them on teardown; only the language runtime needs to update the heads. With `GCD2`, begin/end catch and rethrow select their word by the address returned by libSystem's `___error`, not its value. A missing export or unknown address terminates the guest. Unmarked libSystem always uses main's word and needs neither `___error` nor a queue page. No extra mapping, capability or kernel exception service is needed.

The four bytes `EHW1` at header offset 4084 identify this catch-chain layout without changing the `UNW2` exports or size/tag fields. With GCD2 libSystem and worker-capable libobjc, this provider can participate in a worker activation. Older `UNW2` images have only one head and cannot. The marker grants no access to Foundation or other additional providers.

To check overlapping catches on x86-64 Linux after building `unwind.bin`:

```sh
python3 services/darwin-unwind/test/check-worker.py "$work/unwind.bin" "$work"
```

The harness maps that image RX. Main catches one object, worker catches another, then main throws and catches a third while both earlier catches are active. Each context rethrows using `@throw;` and must release only its own object. The harness uses Clang's Objective-C landing pads on two fixed guest-address stacks; the host supplies the context switch, errno addresses, allocation, retain/release observations and fixture frame lookup. It tests the emitted guest unwinder and personality, not Space's scheduler or concurrent framework dispatch.

Only local, synchronous x86_64 unwinding is exposed. Frames need valid unwind metadata from the provider or an image recognized by the guest dyld query. Unsupported Objective-C LSDA encodings terminate the guest. The engine does not validate hostile compact/DWARF records or implement JIT registration, remote unwinding, signal-frame recovery, Objective-C/C++ exception interoperability, or a custom terminate handler. A fatal upstream abort traps in the guest.
