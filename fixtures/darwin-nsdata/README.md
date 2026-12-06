# NSData and CFData bridging

`nsdata.macho check` prints `NSData: PASS` and exits 0 on success. It sends
Sparkle's `+[NSData dataWithBytes:length:]` selector, mutates the source,
and checks that `-bytes` still contains `a5 00 ff 42` and `-length` is four.
It retains that object with `CFRetain` and later reads its type, length, and
bytes through CoreFoundation before balancing the retain with `-release`.
In the other direction, the client creates a second object with `CFDataCreate`,
retains it with `-retain`, drops the create reference with `CFRelease`, and
checks its bytes and length through NSData. `+[NSData data]` must produce a
zero-length CFData. The client assumes nothing about the empty bytes pointer.

`nsdata.macho unsupported` sends `-isEqualToData:` to a non-nil data object.
The expected Space result is guest exit 127 without the client's return marker.
Running this same x86_64 executable on macOS 27.2 produced `NSData: PASS`
and exit 0 for `check`. The public selector returned there: `unsupported` printed
`NSData isEqualToData: returned` and exited 90. Both output lines
end in a newline. Missing, unknown, or extra arguments exit 64 without output.

## Rebuild and inspect

From the repository root, use Clang and LLD 19.1.7 with the
[pinned macOS 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-nsdata/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/nsdata-rebuild"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/nsdata-rebuild/nsdata.macho"
```

The rebuild compares the thin x86_64 PIE byte-for-byte with `nsdata.macho`.
The load commands and imports are:

| Ordinal | Library | Imports |
| ---: | --- | --- |
| 1 | libobjc | `_objc_msgSend` |
| 2 | Foundation | None |
| 3 | CoreFoundation | `_OBJC_CLASS_$_NSData`, `_CFDataCreate`, `_CFDataGetBytePtr`, `_CFDataGetLength`, `_CFDataGetTypeID`, `_CFGetTypeID`, `_CFRetain`, `_CFRelease` |
| 4 | libSystem | `_puts`, `_strcmp`, `dyld_stub_binder` |
