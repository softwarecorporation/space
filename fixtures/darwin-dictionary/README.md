# Immutable NSDictionary lookup and ownership

`dictionary.macho check` expects `NSDictionary: PASS` followed by LF and exit 0.
Missing, extra, or unknown arguments exit 64 without output. `unsupported`
sends `-allKeys` to a non-nil empty dictionary: the expected Space guest exit
is 127 without the return marker. On macOS the selector should return, so the
expected output is `NSDictionary allKeys returned` followed by LF and exit 90.

On macOS 27.2 the x86_64 binary returned 0 and 90 with those markers. In
Space under QEMU, `check`, `unsupported`, then `check` returned 0, 127, then
0 in a single boot; only the two supported runs printed a client marker.

Both dictionaries come from `+dictionaryWithObjects:forKeys:count:`. With null
arrays and count zero, `-count` must return zero and a lookup must return nil.
For the three-pair case, the client overwrites every entry in both caller arrays
after construction. It reads the pairs in a different order using `-objectForKey:`
and `-objectForKeyedSubscript:`. The keys `pair\0L` and `pair\0R` map to
different values; `pair\0X` must miss. Each key contains six ASCII code units,
including the NUL; Clang emits these three literals in UTF-16LE form.

The third lookup uses the framework's `NSURLIsDirectoryKey` object rather than
the client's equal literal. The client checks that the addresses differ. Its
value is an NSData created with `CFDataCreate`. With the dictionary retained,
the client drops the data's create reference and creates another four-byte data
object. This reuses the first free provider slot if the dictionary failed to
retain its value. The NSData read through the dictionary must still contain
`21 00 e7 49`, not the replacement's `21 00 38 49`.

## Rebuild and inspect

Use Clang and LLD 19.1.7 with the
[pinned macOS 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-dictionary/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/dictionary-rebuild"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/dictionary-rebuild/dictionary.macho"
```

The rebuild compares the thin x86_64 PIE byte-for-byte with `dictionary.macho`.
The `NSDictionary` class reference, constant-string class reference,
`NSURLIsDirectoryKey`, `CFDataCreate`, and `CFRelease` bind to CoreFoundation
(ordinal 3). The only other imports are libobjc's `_objc_msgSend` and
libSystem's `_puts`, `_strcmp`, and `dyld_stub_binder`.
