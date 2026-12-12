# Foundation error domains, user-info keys, file attributes and URL resource keys

[foundation-keys.m](foundation-keys.m) reads eighteen `NSString` pointer slots
declared in the macOS 10.12 SDK's `NSError.h`, `NSFileManager.h`, `NSURLError.h` and `NSURL.h`.
It requires non-nil, pairwise-distinct objects, then checks each object's
`-length` and complete NUL-terminated `-UTF8String`. All expected values are
ASCII, so their UTF-8 byte counts equal their UTF-16 lengths.

| Foundation symbol | Expected text | Length |
| --- | --- | ---: |
| `NSCocoaErrorDomain` | `NSCocoaErrorDomain` | 18 |
| `NSFileGroupOwnerAccountID` | `NSFileGroupOwnerAccountID` | 25 |
| `NSFileModificationDate` | `NSFileModificationDate` | 22 |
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
| `NSURLIsAliasFileKey` | `NSURLIsAliasFileKey` | 19 |
| `NSURLIsDirectoryKey` | `NSURLIsDirectoryKey` | 19 |
| `NSURLVolumeNameKey` | `NSURLVolumeNameKey` | 18 |

For each URL key the client checks `-lengthOfBytesUsingEncoding:NSUTF8StringEncoding`
and reads its counterpart declared in `CFURL.h`: `kCFURLIsAliasFileKey`,
`kCFURLIsDirectoryKey` or `kCFURLVolumeNameKey`. It calls `CFRetain` and
`CFRelease` on both the bridged
NSString and the CFString, then uses `CFStringGetCString` to copy each value
and compare its bytes, including the terminator, with the expected text. All
three keys must be distinct in both APIs; matching NS and CF names need
equal contents, not identical object addresses. After those calls, the client
rereads all twenty-one slots through volatile-qualified pointers and checks
that none changed. It does not create errors or query file properties.

The client also calls `NSFileTypeForHFSTypeCode` from `NSHFSFileTypes.h`.
Space encodes four printable ASCII bytes, most significant first, between
single quotes. The SDK calls the format private; the quotes match
[reported macOS output](https://stackoverflow.com/a/60367676). The client
keeps all five results alive before checking their six-character lengths
and exact bytes: Sloth's `thom`, `lock` and `ulck`, plus `TEXT` and ` A~ `.
Space returns nil for any byte outside 0x20–0x7e, including embedded NUL,
controls, DEL and high bytes. This is a guest limit, not a claim about
macOS handling of those codes. No MacRoman conversion or icon lookup runs.

Success prints `Foundation keys: PASS` followed by LF and returns 0. Failures
return 1 for nil, 2 for a duplicate key, 3 for incorrect NSString length, 4
for incorrect NSString UTF-8 text, 5 for a changed slot, 6 for failed `puts`,
7 for incorrect UTF-8 byte length, 8 for changed identity on retain, or 9
for a failed or incorrect CF string copy. Status 10 means `NSZeroRect` from
`NSGeometry.h` did not contain four positive-zero doubles. Status 11 means
a missing or wrong-length HFS string, 12 incorrect HFS bytes, and 13 a
non-nil result for an unsupported code.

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

The script checks that all six URL-key imports bind to CoreFoundation at
ordinal 2 and the HFS function binds lazily to Foundation, then compares
the rebuilt x86-64 executable byte-for-byte with
[foundation-keys.macho](foundation-keys.macho) (14,480 bytes; SHA-256
`65c5787409961cfebfc08aefa71dbba24d7b667728606c520cdd94cd1d14dd0d`).

| Ordinal | Library | Non-lazy binds | Lazy binds |
| --- | --- | --- | --- |
| 1 | Foundation | First fifteen symbols above and `_NSZeroRect` via `__got` | `_NSFileTypeForHFSTypeCode` |
| 2 | CoreFoundation | `_NSURLIsAliasFileKey`, `_kCFURLIsAliasFileKey`, `_NSURLIsDirectoryKey`, `_kCFURLIsDirectoryKey`, `_NSURLVolumeNameKey`, `_kCFURLVolumeNameKey` | `_CFStringGetCString`, `_CFRelease`, `_CFRetain` |
| 3 | libobjc | `_objc_msgSend` | — |
| 4 | libSystem | `dyld_stub_binder` | `_puts`, `_strcmp` |

All twenty-one string imports bind in `__DATA,__const` as pointers with zero
addend. Each resolves to the address of the exported slot, not the object
itself. Although `NSURL.h` belongs to Foundation, the 10.12 SDK exports the
three `NSURL` symbols from CoreFoundation, which the fixture links explicitly.
