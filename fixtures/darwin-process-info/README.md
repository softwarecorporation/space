# NSProcessInfo identity and selector lookup

Run `process-info.macho check`. No stdin or resources are needed. Success
exits 0 with one line on stdout: `NSProcessInfo: PASS pid=<PID>\n`. `<PID>`
is the process identifier in decimal (no sign or leading zero); `\n` is one
LF byte. Missing, extra or unknown arguments exit 64 without output.

The linked metaclass symbol must match runtime lookup by class name.
The client checks that `+[NSProcessInfo processInfo]` returns the same non-nil
object twice and that `-processIdentifier` is positive, equals `getpid()`,
and stays unchanged across the selector checks. Run twice in one Space boot
and compare the two reported PIDs: each launch must have a different one.
The test does not assume consecutive PIDs or query the operating system version.

| Receiver of `+instancesRespondToSelector:` | Selector | Expected |
| --- | --- | --- |
| `NSProcessInfo` | `processIdentifier` | YES: instance method |
| `NSProcessInfo` | `processInfo` | NO: class method only |
| `NSProcessInfo` | `fixtureAbsentProcessInfoMethod` | NO: no implementation |
| `NSProcessInfo` | `init` | YES: inherited from `NSObject` |
| `NSObject` | `processIdentifier` | NO: implemented on the subclass, not its parent |

## Rebuild and inspect

From the repository root, with Clang/LLD 19.1.7 and the [pinned macOS 10.12
SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/process-info-client/rebuild
bash fixtures/darwin-process-info/rebuild.sh "$sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/process-info.macho"
```

The script compares the linked x86_64 PIE byte-for-byte against the included
`process-info.macho` (13,392 bytes, SHA-256
`22a856f6b7c2befb895ef9e7210f83c017f8f8ef652f2e78d3b895086f78d98f`).

| Ordinal | Dylib | Imported symbols |
| --- | --- | --- |
| 1 | libobjc | `_objc_msgSend`, `_objc_getMetaClass`, `_OBJC_CLASS_$_NSObject` |
| 2 | Foundation | `_OBJC_CLASS_$_NSProcessInfo`, `_OBJC_METACLASS_$_NSProcessInfo` |
| 3 | libSystem | `dyld_stub_binder`, `_getpid`, `_strcmp`, `_write` |
