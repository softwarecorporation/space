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

## Rebuild and inspect

Use Clang/LLD 19.1.7 and the [sparse SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-cfdata/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/cfdata"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/cfdata/cfdata.macho"
```

The script compares the result byte-for-byte with `cfdata.macho` (13,184 bytes;
SHA-256 `df606bd2d833ef8b69e92b81618e29e3aed45492e8fd25a13500ea7c5d7d4632`).
The binary imports `AXValueCreate`, `AXValueGetTypeID`, and `AXValueGetValue`
from ApplicationServices; `CFDataCreate`, `CFDataGetBytePtr`, `CFDataGetLength`,
`CFDataGetTypeID`, `CFGetTypeID`, `CFRetain`, and `CFRelease` from
CoreFoundation; and `puts` and `dyld_stub_binder` from libSystem.
