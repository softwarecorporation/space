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

## Process Manager identity

Pack `process-name.macho` with libSystem, CoreGraphics, ApplicationServices
and CoreFoundation. Run `darwinrun alias process-name.macho`. Rename the
packed input to `Renamed`, repack and run `darwinrun alias Renamed`. Both
runs must exit 0. The client alternates between `kCurrentProcess` and the
serial number returned for `getpid()` across 100 copy/release cycles. It
rejects unrelated identifiers and null arguments and checks the name against
the expected basename supplied as the argument, independently of `argv[0]`.

## Waiting in a childless activation

`waitpid.macho` is a C client linked only to libSystem. It starts a GCD worker
and checks that both contexts see the same PID. While the worker is live, the
main context calls `waitpid` for any child, its own process group, a specific
process group, its own PID and an unrelated positive PID. Without fork or
spawn, every valid call returns `-1` with `ECHILD`, even with `WNOHANG`.
Invalid option bits return `EINVAL` instead. Neither failure changes the
status word, and the worker's `errno` survives the main context's calls.

Run `darwinrun waitpid` twice with `waitpid.macho` as the linked executable.
Each launch prints `waitpid: no children with live GCD worker: PASS` and exits 0.
This follows the [Libc option check](https://github.com/apple-oss-distributions/Libc/blob/337e89574a59b5259d3c953a425bbd3bb2ffff04/gen/FreeBSD/waitpid.c#L52-L66)
and [XNU's no-child case before `WNOHANG`](https://github.com/apple-oss-distributions/xnu/blob/88cc0b975a863932db8d475bd87c96c73292f9a3/bsd/kern/kern_exit.c#L1772-L1781).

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
