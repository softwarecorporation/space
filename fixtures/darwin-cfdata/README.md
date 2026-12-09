# Immutable CFData copies and lifetime

`cfdata.macho` is an x86_64 PIE console client linked against the macOS 10.12
SDK. It takes no arguments, uses the default allocator (`NULL`), and needs
neither bundle resources nor a GUI. On success it prints `CFData: PASS` plus
LF and exits 0. On a failed check it returns the following status instead:

| Exit | Failed check |
| --- | --- |
| 1 | Empty data has a valid CFData type ID and length zero. Its byte pointer may be null or non-null. |
| 2 | Mutating the source after creation leaves the four copied bytes, including an embedded NUL, unchanged. |
| 3 | Two live data instances have distinct identities and preserve their respective contents. |
| 4 | `CFRetain` returns the original instance. |
| 5 | After releasing both Create references, the retained data coexists with a live AXValue containing a CFRange. The types differ, and both payloads remain readable. |
| 6 | Each of 256 three-byte temporary data objects preserves its payload and is distinct from the retained object. Each is released before creating the next. |
| 7 | The retained data still contains its original bytes after releasing the AXValue and all temporary data objects. |
| 8 | Writing the success line failed. |
| 9–10, 15 | Two 1,920-byte copies failed to preserve independent contents across source mutation, retention, release and reuse. |
| 11–14 | Space's `bounded` invocation checks that a full libSystem heap refuses another large copy without consuming a slot, inline data still fits, and the heap becomes reusable on final release. |
| 16 | Two further 1,024-byte copies must survive in the negotiated overflow pool while the primary pool stays full. |

## Rebuild and inspect

Use Clang/LLD 19.1.7 and the [sparse SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-cfdata/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/cfdata"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/cfdata/cfdata.macho"
```

The script compares the result byte-for-byte with `cfdata.macho` (17,456 bytes;
SHA-256 `b4e10433458fde3101d2fa6ba73fa79e0ea57233d932d304a1d02541072b18c6`).
The binary imports `AXValueCreate`, `AXValueGetTypeID`, and `AXValueGetValue`
from ApplicationServices; `CFDataCreate`, `CFDataGetBytePtr`, `CFDataGetLength`,
`CFDataGetTypeID`, `CFGetTypeID`, `CFRetain`, and `CFRelease` from
CoreFoundation; and `malloc`, `free`, `memcpy`, `strcmp`, `puts` and `dyld_stub_binder` from libSystem.

## Shared-slot lifetime

The same rebuild also compares [slot-reuse.macho](slot-reuse.macho) byte for
byte. This [ordinary SDK client](slot-reuse.c) holds a copy of heap-backed
CFData while removing its preference entry, creating an AX application ref
and freeing an independent AuthorizationRef. It checks the copied byte and
pid for 128 iterations. In QEMU use kinds 21, 23, 24, 28, 29 and 39; expect
`CF/AX/Security slot reuse: PASS` and exit 0, including on relaunch. Neither
SDK client requests a global queue.

The [Linux x86-64 pthread check](check-slots.c) maps **the built provider
images**, not a model. Two callers each retain the same object 50,000 times;
the test inspects the count before permitting either to release. Three callers
then fill and empty the page 128 times using 31 CFData objects, 31 AX refs
and two AuthorizationRefs. Holding libSystem's allocation-map lock lets the
test stop a real creation inside `malloc` and a real array → key → DER final
release inside `free`. It checks that the unpublished or retiring objects
cannot be acquired and that the three retiring slots become reusable only
after cleanup finishes. Run with the current kind 21, 28, 29 and 39 images:

```bash
cc -O2 -std=c11 -Wall -Wextra -Werror -pthread fixtures/darwin-cfdata/check-slots.c -o "$out/check-slots"
timeout 15 "$out/check-slots" "$out/corefoundation.bin" "$out/applicationservices.bin" \
  "$out/security.bin" "$out/libsystem.bin" fixtures/darwin-security/dsa-public.der
```

Two threads also convert distinct 640-unit UTF-16 literals into the same
cold cache. Both 1,921-byte strings fit. Previously the two callers could
receive the same storage; the test checks both saved byte sequences and
pointer identities across 256 fresh caches. Published bytes last until exit.

## Mutable data across callers

In each of 128 rounds two pthreads append numbered records to one retained
`NSMutableData` while a third reads lengths and takes immutable copies. Each
copy must be an exact prefix of the final data, with no missing, duplicated
or torn records. The last copy remains valid after the source's final release.
Serial self-appends cover inline storage, inline-to-heap growth and heap
replacement. A source range that only partly overlaps the receiver's bytes
is refused, not read past the end. In Space the existing
[SDK fixture](../darwin-mutable-data/) exercises both bridges and copy isolation
through real Objective-C message dispatch; it does not start a worker.

`bytes`, `mutableBytes` and `CFDataGetBytePtr` return **borrowed** pointers.
Callers must keep the object live and exclude resizing while using a pointer,
including when passing it to an append or to `CFDataCreate`. Writers through
`mutableBytes` must also exclude concurrent byte reads, copies and writes.
A length read and a later pointer read are not a transaction; take an immutable
copy for a stable view. Allocation still uses the shared 3,840-byte heap:
growth needs room for old and new storage, and a void append fails closed if
it cannot allocate. A slot address has no generation number after reuse.

These checks do not admit CoreFoundation or Security to a Space worker or
establish safety for stream state or concurrent edits to a Security transform.
