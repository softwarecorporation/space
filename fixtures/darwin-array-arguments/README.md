# NSArray argument construction and enumeration

[array-arguments.m](array-arguments.m) uses `NSArray.h` from the macOS 10.12
SDK to exercise the messages Sparkle uses to assemble its argument list
(`+arrayWithObjects:count:` and `-arrayByAddingObject:`) and traverse its
appcast query results (`-objectEnumerator` and `-nextObject`). Both array class
references bind to CoreFoundation, as in the [mutable-array fixture](../darwin-mutable-array/README.md).

On macOS run only `./array-arguments.macho check`. Success prints
`NSArray arguments: PASS` followed by LF and exits 0. It checks six ordered
slots after overwriting the caller's buffer, including two occurrences of
one `NSObject` subclass instance. Its `retain`/`release` callbacks record
two holds; a second probe observes a hold for the appended argument. The
original array stays unchanged. Further checks cover appending to an empty
array, constructing 16 elements directly and by appending to 15, and editing
a mutable source without changing the snapshot returned by the append.

Two cursors traverse the same immutable six-element array, with one starting
a slot ahead of the other. Each must return the expected objects in order,
including both occurrences of the repeated probe. Both must keep returning
`nil` after exhaustion. An empty array must return a non-nil enumerator whose
first two `nextObject` calls both return `nil`.

On Space, `bash scripts/check-foreign-syscalls.sh` also runs `overflow`
(construct 17) and `append-overflow` (append to 16). Each mode writes a
marker immediately before the message and must stop with guest status 127.
Any return, including nil or a truncated result, exits 90 and fails the gate.
The 16-element limit is Space policy, not a macOS limit.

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
(18,656 bytes; SHA-256 `f9e43fba94c7c6d00965bde1162438119887a945f9a7f3b32c59c04d1a0b261d`).
