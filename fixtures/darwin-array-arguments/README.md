# NSArray argument construction and enumeration

[array-arguments.m](array-arguments.m) uses `NSArray.h` from the macOS 10.12
SDK to exercise the messages Sparkle uses to assemble its argument list
(`+arrayWithObjects:count:` and `-arrayByAddingObject:`) and traverse its
appcast query results (`-objectEnumerator` and `-nextObject`). Both array class
references bind to CoreFoundation, as in the [mutable-array fixture](../darwin-mutable-array/README.md).

On macOS run `./array-arguments.macho check` and `./array-arguments.macho capacity`. Success prints
`NSArray arguments: PASS` followed by LF and exits 0. It checks six ordered
slots after overwriting the caller's buffer, including two occurrences of
one `NSObject` subclass instance. Its `retain`/`release` callbacks record
two holds; a second probe observes a hold for the appended argument. The
original array stays unchanged. Further checks cover appending to an empty
array, constructing 16 elements directly and by appending to 15, and editing
a mutable source without changing the snapshot returned by the append.

`enumerateObjectsUsingBlock:` visits no elements of the empty array. For
the six-element array it passes each original element and its zero-based
index, then stops when the fourth callback sets the SDK's `BOOL` flag.
The four callback autoreleases drain before enumeration returns. A reference
deferred by the caller remains held until its outer pool drains.

Two cursors traverse the same immutable six-element array, with one starting
a slot ahead of the other. Each must return the expected objects in order,
including both occurrences of the repeated probe. Both must keep returning
`nil` after exhaustion. An empty array must return a non-nil enumerator whose
first two `nextObject` calls both return `nil`.

The same executable consumes one element with `nextObject`, then reads the
rest with a compiled `for … in` loop. It also requests two slots at a time
through `NSFastEnumerationState` and checks the items and mutation counter.

`capacity` constructs 32 alternating elements directly and by appending to 31.
On Space, `bash scripts/check-foreign-syscalls.sh` also runs `overflow`
(construct 33), `append-overflow` (append to 32), `mutable-overflow` (add to a verified full mutable array) and `mutation` (explicitly
report a mutation to libobjc). Each mode writes a
marker immediately before the message and must stop with guest status 127.
Any return, including nil or a truncated result, exits 90 and fails the gate.
The 32-element limit is Space policy, not a macOS limit.

## Rebuild from the repository root

Use Clang/LLD 19.1.7 and the [macOS 10.12 SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`:

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/enum-fixture/rebuilt
bash fixtures/darwin-array-arguments/rebuild.sh "$sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/array-arguments.macho"
```

The rebuild compares the x86_64 PIE byte-for-byte against the fixture
(23,712 bytes; SHA-256 `5fc388836b2dcaa28771ef0250efc9fa46d9d71b86cf525f884eaecae67f1209`).
