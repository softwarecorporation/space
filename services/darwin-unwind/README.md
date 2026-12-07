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

`objc-eh.c` is a separate language personality linked into the same RX image. It reads Clang's x86_64 call-site and action tables and delegates typed catches to libobjc's `can_catch` slot. A throw retains its object and allocates a guest heap record. Rethrow reuses that record; the last catch releases the object and frees the record. The catch-stack head is a word in the guest's private launch stack, not in the provider. See the [compiler-generated catch fixture](../../fixtures/darwin-objc-catch/).

Only local, synchronous x86_64 unwinding is exposed. Frames need valid unwind metadata from the provider or an image recognized by the guest dyld query. Unsupported Objective-C LSDA encodings terminate the guest. The engine does not validate hostile compact/DWARF records or implement JIT registration, remote unwinding, signal-frame recovery, Objective-C/C++ exception interoperability, or a custom terminate handler. A fatal upstream abort traps in the guest.
