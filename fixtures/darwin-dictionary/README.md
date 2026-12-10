# NSDictionary lookup and key snapshots

`dictionary.macho check` prints `NSDictionary: PASS` and exits 0. It requires
a non-nil empty `allKeys` array. With an 18-key immutable dictionary, it
releases the dictionary and uses ordinary `for ... in` to verify that every
key occurs once across multiple batches, without assuming an order.

The mutable case inserts a guest `NSCopying` key, retains the snapshot,
removes the key, adds a different key, releases the dictionary and drains
the autorelease pool. Only the original key remains in the snapshot. It is
deallocated when the caller releases the snapshot. The key's `retain` also
does a nested dictionary lookup, which must succeed.

Space runs these controls in both the plain and XML Foundation providers:

| Argument | Operation | Expected guest exit |
| --- | --- | --- |
| `unsupported` | Request key sorting by value from a non-nil dictionary. | 127 |
| `conflict` | In the key's `retain`, try to mutate the source during `allKeys`. | 127 |
| `immutable` | Try to append an object to the returned array. | 127 |

Each refusal must follow its specific client marker. `check` passes again in
the same boot. Missing, extra or unknown arguments exit 64.

## Graphical collection storage

`large.m` is linked twice from the same object. Only `large-graphical.macho`
imports AppKit. With the negotiated graphical heap, dictionary snapshots above
32 elements own a guest malloc buffer, and mutable dictionaries grow their
pair buffers from 16 up to 128 pairs. Final release frees the buffers. Other
NSArray constructors, static arrays and XML arrays retain their existing layout
and limits. The console still rejects the 33rd snapshot element or 17th pair.

`check` constructs the 65-entry case; `maximum` tests 128. Each fills the
legacy allocator pools, fast-enumerates the keys, checks every index in reverse
against that enumeration, and inserts and looks up every reverse mapping.
It removes the entries, releases the dictionaries, drains the pool, rechecks
both snapshots and observes exactly one deallocation per key after their last
release. A single 32 KiB allocation must then succeed. `cursor` switches from
`nextObject` to fast enumeration mid-snapshot. `conflict` attempts to mutate
the dictionary during a snapshot retain; Space must exit 127. `overflow-keys`
and `overflow-pairs` reject 129 rather than truncating the request. These limits
are Space policy, not limits on macOS.

The original lookup tests use `+dictionaryWithObjects:forKeys:count:`. With null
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
The dictionary classes, constant-string class reference, `NSURLIsDirectoryKey`,
`CFDataCreate` and `CFRelease` bind to CoreFoundation (ordinal 3). The client
also imports libobjc's pool push/pop and fast enumeration mutation entry.
