# Foundation selector and class-name lookup

`SelectorProbe.app` calls the SDK's `NSSelectorFromString` twice for each of
two method names. The executable checks `probeSeed` against its `@selector`
and sends it with a typed `objc_msgSend`. The framework checks `probeMix:`
against its own `@selector` and dispatches it with the first method's integer
result. Each method prints when it runs; the client checks both return values.

The client saves five strings: `NSStringFromClass` for `SelectorProbe`,
`SelectorMixer`, and `NSObject`, and `NSStringFromSelector` for `probeSeed`
and `probeMix:`. It queries all five another 256 times in one process, checking
`length` and `UTF8String` each time. Allocating even one eight-byte slot per
call would exhaust Space's 4 KiB object arena. The client then sends `+alloc`
to `NSObject` until it returns nil and reads all five original strings again.
The check requires stable contents, not identical string pointers.

The negative cases describe Space's current subset, not macOS behavior.
`Mix:` is a suffix, not an entry in either image's `__TEXT,__objc_methname`.
`sharedProbe` has an entry in both images, with no single canonical address.
`nonclass` passes the string instance `@"SelectorProbe"` instead of a class.
`nonselector` passes a writable C array containing `probeSeed`, not the selector entry.
All four lookups must stop the guest with exit 127 before returning to the caller.
`scripts/check-foreign-syscalls.sh` checks the complete serial transcript and
launches the positive case again after each refusal.

Rebuild and compare both Mach-O files from the repository root with LLVM 19:

```sh
bash fixtures/darwin-selector/rebuild.sh \
  .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk \
  .amp/in/orb-backup/class-name-fixture/rebuilt
```
