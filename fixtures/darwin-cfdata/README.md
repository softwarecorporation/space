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

## Rebuild and inspect

Use Clang/LLD 19.1.7 and the [sparse SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-cfdata/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/cfdata"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/cfdata/cfdata.macho"
```

The script compares the result byte-for-byte with `cfdata.macho` (17,456 bytes;
SHA-256 `1d7d49dc737b816f8c5e58bd64db3db306780b3ede0f3f6170111b6b532a9eaf`).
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

These checks do not admit CoreFoundation or Security to a Space worker.
Mutable data, stream state, concurrent edits of a single Security transform graph,
and the lifetime of borrowed values during concurrent mutation are not
covered by this guarantee. A caller still needs an owned or otherwise live
reference; a slot address has no generation number after reuse.
