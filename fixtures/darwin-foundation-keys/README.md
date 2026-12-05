# Foundation error domain and file attribute names

[foundation-keys.m](foundation-keys.m) reads eight `NSString` pointer slots
declared in the macOS 10.12 SDK's `NSError.h` and `NSFileManager.h`. The client
expects each object to be non-nil and distinct from all seven others. It sends
`-length` and `-UTF8String` to each, comparing the full NUL-terminated text to
the public symbol spelling. These names are ASCII, so their byte counts equal
their UTF-16 lengths:

| Expected text | Length |
| --- | ---: |
| `NSCocoaErrorDomain` | 18 |
| `NSFileGroupOwnerAccountID` | 25 |
| `NSFileOwnerAccountID` | 20 |
| `NSFilePosixPermissions` | 22 |
| `NSFileSize` | 10 |
| `NSFileType` | 10 |
| `NSFileTypeDirectory` | 19 |
| `NSFileTypeSymbolicLink` | 22 |

After the messages, the client rereads every slot through a volatile-qualified
pointer and compares it to the saved identity. Success prints `Foundation keys: PASS`
followed by LF and returns 0. Failures return 1 for nil, 2 for an alias, 3 for
an incorrect length, 4 for NULL or incorrect UTF-8 text, 5 for a changed slot,
or 6 if `puts` failed. The client does not create errors, inspect files, or
call CoreFoundation.

## Rebuild and inspect

Use Clang and LLD 19.1.7 with the [macOS 10.12 SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```bash
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/fkeys-fixture/rebuild
bash fixtures/darwin-foundation-keys/rebuild.sh "$sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/foundation-keys.macho"
sha256sum "$out/foundation-keys.macho"
```

The script compares the rebuilt x86-64 executable byte-for-byte with
[foundation-keys.macho](foundation-keys.macho) (13,248 bytes; SHA-256
`cab2c1f4e7f7dd7223ce4080d7fe0e792f47c2c763b03d3ccd9590aa4fedf078`).

| Ordinal | Library | Non-lazy binds | Lazy binds |
| --- | --- | --- | --- |
| 1 | Foundation | Eight names above, in `__DATA,__const` | — |
| 2 | libobjc | `_objc_msgSend` | — |
| 3 | libSystem | `dyld_stub_binder` | `_puts`, `_strcmp` |

The eight Foundation binds are pointers with zero addend. Each resolves to the
address of the exported slot, not the object itself; the client loads the
object from that address on each pass.
