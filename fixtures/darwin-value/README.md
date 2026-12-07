# NSValue nonretained-object keys

This SDK-linked client exercises the key pattern used by Sparkle’s updater
dictionary. It sends Objective-C messages; it does not load Sparkle.

| Mode | Expected behavior in Space |
| --- | --- |
| `check` | Prints `NSValue: PASS` and exits 0 after the checks below. |
| `unsupported` | Writes `NSValue: sending valueWithBytes:objCType:` before asking NSValue to box a two-`int` struct. Space must stop the guest with exit 127. A returning factory instead yields guest exit 90 (object) or 13 (`nil`). |
| Missing, extra or unknown argument | No stdout, exit 64. |

`check` calls `valueWithNonretainedObject:` separately for two live updater
objects. It verifies that `nonretainedObjectValue` returns the original
referent. Distinct boxes for one updater retrieve, replace, and remove its
entry in an `NSMutableDictionary`. An entry for the second updater and one
for an `NSString` key survive those operations with their values unchanged.

Each updater counts extra owners in its own `retain`/`release` methods. The
client first checks that an explicit retain increments that count, then
balances it. The count must be zero after boxing, while the keys are stored,
and after removal. This does not rely on `retainCount` or message a dangling
referent. The foreign QEMU gate runs `check`, `unsupported`, then `check`
again and compares the entire command transcript. The same Mach-O printed
`NSValue: PASS` and exited 0 on macOS 27.2. Its typed factory returned an
object on macOS (exit 90); Space stopped the guest at that send (exit 127).

## Rebuild and inspect

From the repository root, with Clang/LLD 19.1.7 and the macOS 10.12 SDK at
revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`:

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/darwin-value-fixture/rebuild
bash fixtures/darwin-value/rebuild.sh "$sdk" "$out"
sha256sum "$out/value.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/value.macho"
```

`rebuild.sh` compares the rebuilt x86_64 PIE with the included 18,584-byte
executable (SHA-256 `30246375292c9c1a01770637544ceb14205c5621de3535903ac6b561a1428e36`).

| Ordinal | Dylib | Imported symbols |
| --- | --- | --- |
| 1 | libobjc | `_objc_msgSend`, `_OBJC_CLASS_$_NSObject`, `_OBJC_METACLASS_$_NSObject`, `__objc_empty_cache` |
| 2 | Foundation | `_OBJC_CLASS_$_NSValue` |
| 3 | CoreFoundation | `_OBJC_CLASS_$_NSMutableDictionary`, `___CFConstantStringClassReference` |
| 4 | libSystem | `dyld_stub_binder`, `_puts`, `_write`, `_strcmp` |
