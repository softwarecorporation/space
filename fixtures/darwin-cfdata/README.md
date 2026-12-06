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
