# AppKit application notification names

[app-notifications.m](app-notifications.m) reads two data exports declared in
the macOS 10.12 SDK's `NSApplication.h`. Each must hold a non-nil `NSString *`
distinct from the other. The client sends `-length` and `-UTF8String` to each
object, compares the complete NUL-terminated bytes, then rereads both slots to
check that neither pointer changed. The SDK names contain only ASCII, so their
UTF-16 lengths are 40 (`NSApplicationDidBecomeActiveNotification`) and
38 (`NSApplicationWillTerminateNotification`).

Success prints `AppKit notification names: PASS` followed by LF and returns 0.
A nil or aliased pointer returns 1; an incorrect length or string returns 2 or
3 for the active name, 4 or 5 for the terminate name. A changed pointer returns
6 and a failed `puts` returns 7. The client does not start an application,
register an observer, post a notification, or call CoreFoundation.

## Rebuild and inspect

Use Clang and LLD 19.1.7 and the same [macOS 10.12 SDK checkout as the AppKit
fixture](../darwin-appkit/README.md#rebuild-and-inspect), revision
`041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the Space repository root:

```bash
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/appnotifs-fixture/rebuild
bash fixtures/darwin-app-notifications/rebuild.sh "$sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/app-notifications.macho"
sha256sum "$out/app-notifications.macho"
```

The rebuild compares the x86-64 Mach-O byte-for-byte with the included client
(13,024 bytes; SHA-256 `bf801b79af55120cf8c6dbae703806b897c5818892a070c1b64c2bc92f48eeb7`).
Its only direct dependencies and bind records are:

| Ordinal | Library | Non-lazy (`__DATA,__got`) | Lazy |
| --- | --- | --- | --- |
| 1 | AppKit | `_NSApplicationWillTerminateNotification` at `0x100002008`; `_NSApplicationDidBecomeActiveNotification` at `0x100002010` | — |
| 2 | libobjc | `_objc_msgSend` | — |
| 3 | libSystem | `dyld_stub_binder` | `_puts`, `_strcmp` |

The two AppKit binds are pointer binds with zero addend: the GOT holds the
address of each exported slot, not the `NSString` itself. In `llvm-objdump-19
--macho --disassemble` output, `_main` dereferences those addresses before the
message sends and again before printing success. No Foundation import ordinal
or `NSString` class reference is needed for these instance messages.
