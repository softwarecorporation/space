# Foundation error domains, user-info keys and file attributes

[foundation-keys.m](foundation-keys.m) reads fourteen `NSString` pointer slots
declared in the macOS 10.12 SDK's `NSError.h`, `NSFileManager.h` and `NSURLError.h`.
It requires non-nil, pairwise-distinct objects, then checks each object's
`-length` and complete NUL-terminated `-UTF8String`. All expected values are
ASCII, so their UTF-8 byte counts equal their UTF-16 lengths.

| Foundation symbol | Expected text | Length |
| --- | --- | ---: |
| `NSCocoaErrorDomain` | `NSCocoaErrorDomain` | 18 |
| `NSFileGroupOwnerAccountID` | `NSFileGroupOwnerAccountID` | 25 |
| `NSFileOwnerAccountID` | `NSFileOwnerAccountID` | 20 |
| `NSFilePosixPermissions` | `NSFilePosixPermissions` | 22 |
| `NSFileSize` | `NSFileSize` | 10 |
| `NSFileType` | `NSFileType` | 10 |
| `NSFileTypeDirectory` | `NSFileTypeDirectory` | 19 |
| `NSFileTypeSymbolicLink` | `NSFileTypeSymbolicLink` | 22 |
| `NSLocalizedDescriptionKey` | `NSLocalizedDescription` | 22 |
| `NSLocalizedFailureReasonErrorKey` | `NSLocalizedFailureReason` | 24 |
| `NSOSStatusErrorDomain` | `NSOSStatusErrorDomain` | 21 |
| `NSPOSIXErrorDomain` | `NSPOSIXErrorDomain` | 18 |
| `NSURLErrorFailingURLErrorKey` | `NSErrorFailingURLKey` | 20 |
| `NSUnderlyingErrorKey` | `NSUnderlyingError` | 17 |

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
[foundation-keys.macho](foundation-keys.macho) (13,680 bytes; SHA-256
`c08dc70d73975705396e702b5d0d0fa88588923955533274d9ced3a304a171cd`).

| Ordinal | Library | Non-lazy binds | Lazy binds |
| --- | --- | --- | --- |
| 1 | Foundation | All fourteen symbols above, in `__DATA,__const` | — |
| 2 | libobjc | `_objc_msgSend` | — |
| 3 | libSystem | `dyld_stub_binder` | `_puts`, `_strcmp` |

The Foundation binds are pointers with zero addend. Each resolves to the
address of the exported slot, not the object itself; the client loads the
object from that address on each pass.
