# Foundation selector lookup

`SelectorProbe.app` calls the SDK's `NSSelectorFromString` twice for each of
two method names. The executable checks `probeSeed` against its `@selector`
and sends it with a typed `objc_msgSend`. The framework checks `probeMix:`
against its own `@selector` and dispatches it with the first method's integer
result. Each method prints when it runs; the client checks both return values.

The negative cases describe Space's current subset, not macOS behavior.
`Mix:` is a suffix, not an entry in either image's `__TEXT,__objc_methname`.
`sharedProbe` has an entry in both images, with no single canonical address.
Both lookups must stop the guest with exit 127 before returning to the caller.
`scripts/check-foreign-syscalls.sh` checks the complete serial transcript and
launches the positive case again after each refusal.

Rebuild and compare both Mach-O files from the repository root with LLVM 19:

```sh
bash fixtures/darwin-selector/rebuild.sh \
  .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk \
  .amp/in/orb-backup/selector-fixture/rebuilt
```
