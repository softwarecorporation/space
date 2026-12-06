# CoreFoundation-ordinal NSMutableArray

[mutable-array.m](mutable-array.m) uses the public `NSArray.h` from Apple's
macOS 10.12 SDK. Its x86_64 executable links libobjc, CoreFoundation, and
libSystem, **not** Foundation. The `NSMutableArray` class reference binds to
CoreFoundation (ordinal 2). Neither mode assumes a concrete class-cluster name.

## Run

```sh
./mutable-array.macho check
./mutable-array.macho bounds
```

`check` prints `NSMutableArray: PASS` plus LF and exits 0 only after verifying:

* The runtime superclass of `NSMutableArray` is `NSArray`.
* Two calls to `+array` yield independent, initially empty mutable arrays.
  Repeated `addObject:` preserves duplicates and order. Removing the middle
  and then the first element shifts the survivors without changing the other array.
* A third array, created with `alloc`/`init`, retains an element once per slot.
  The caller owns a live `SlotProbe`; its instance `retain` and `release` methods
  track only extra owners. Adding it twice takes two holds, removing one drops
  just that hold, and the remaining element still answers `slotOwners`.
  Releasing the array drops its final hold. No tagged-pointer retain counts or
  private array representations are inspected.
* A runtime class object (`NSMutableArray` itself) can be inserted, retrieved
  by identity, and removed without losing the probe in the adjacent slot.

`bounds` writes `NSMutableArray: testing removal at count` plus LF directly to
stdout (so redirection does not buffer it), then sends `removeObjectAtIndex:`
with the current count of a one-element array. Native macOS should terminate
on the uncaught range exception; Space should refuse the operation. A return
status of 90 means the invalid removal returned. Unknown or missing modes exit 64.

## Rebuild and inspect

Use Clang/LLD 19.1.7 and the [macOS 10.12 SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/mutable-array/fixture/rebuild
bash fixtures/darwin-mutable-array/rebuild.sh "$sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/mutable-array.macho"
```

The script compares the freshly linked PIE byte-for-byte with the fixture
(18,448 bytes; SHA-256 `b9e1bd1cc74abb797aaa708db96766cc3bb8818d510b5c22b2028395fd0b6942`).
