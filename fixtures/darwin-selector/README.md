# Foundation selector and class-name lookup

`SelectorProbe.app` calls the SDK's `NSSelectorFromString` twice for each of
two method names. The executable checks `probeSeed` against its `@selector`
and sends it with a typed `objc_msgSend`. The framework checks `probeMix:`
against its own `@selector` and dispatches it with the first method's integer
result. Each method prints when it runs; the client checks both return values.

Both classes also implement `+sharedProbe`. In `shared` mode the client looks
up that name with `NSSelectorFromString`; in `uid-shared` mode both images
call `sel_getUid` on their own C literal. The results must equal the executable's
`@selector(sharedProbe)` and round-trip through `NSStringFromSelector`. A typed
send to each class must print that class's marker. This checks public lookup
and dispatch, not rewriting of raw selector references in the framework.
These two modes can also run against native macOS without the allocation test.

`NSClassFromString` must recover the original class from each of the three
class names below. Empty, unknown and embedded-NUL names must return nil.

The client saves five strings: `NSStringFromClass` for `SelectorProbe`,
`SelectorMixer`, and `NSObject`, and `NSStringFromSelector` for `probeSeed`
and `probeMix:`. It queries all five another 256 times in one process, checking
`length` and `UTF8String` each time. Allocating even one eight-byte slot per
call would exhaust Space's 4 KiB object arena. The client then sends `+alloc`
to `NSObject` until it returns nil and reads all five original strings again.
The check requires stable contents, not identical string pointers.

The negative cases describe Space's current subset, not macOS behavior.
`Mix:` is a suffix, not an entry in either image's `__TEXT,__objc_methname`.
`nonclass` passes the string instance `@"SelectorProbe"` instead of a class.
`nonselector` passes a writable C array containing `probeSeed`, not the selector entry.
All three lookups must stop the guest with exit 127 before returning to the caller.
The separate C client in `uid.macho` also checks that `sel_getUid("dynamicName")`,
whose name is absent from both images, is refused; no new selector is registered.
`scripts/check-foreign-syscalls.sh` checks the complete serial transcript and
launches the positive case again after each refusal.

Rebuild and compare both Mach-O files from the repository root with LLVM 19:

```sh
bash fixtures/darwin-selector/rebuild.sh \
  .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk \
  .amp/in/orb-backup/class-name-fixture/rebuilt
```
