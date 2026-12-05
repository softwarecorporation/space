# AppKit notification names and recycle operation

[app-notifications.m](app-notifications.m) reads four AppKit data exports from
the macOS 10.12 SDK. Each must hold a distinct, non-nil `NSString *`. The client
sends `-length` and `-UTF8String` to each object, compares the complete
NUL-terminated bytes, then rereads all four slots to check pointer stability.

| SDK export | Expected UTF-8 string | UTF-16 units / UTF-8 bytes |
| --- | --- | --- |
| `NSApplicationDidBecomeActiveNotification` | `NSApplicationDidBecomeActiveNotification` | 40 / 40 |
| `NSApplicationWillTerminateNotification` | `NSApplicationWillTerminateNotification` | 38 / 38 |
| `NSWorkspaceRecycleOperation` | `recycle` | 7 / 7 |
| `NSWorkspaceWillPowerOffNotification` | `NSWorkspaceWillPowerOffNotification` | 35 / 35 |

The expected values for both `NSWorkspace` exports were measured on macOS 27.2.
The fixture intentionally uses the deprecated `NSWorkspaceRecycleOperation` data
export to check its ABI. It does not perform a file operation or power off the host.

Success prints `AppKit notification names: PASS` followed by LF and returns 0.
A nil or aliased pointer returns 1; an incorrect length or string returns 2 or
3 for the active name, 4 or 5 for the terminate name, 8 or 9 for the recycle
operation, and 10 or 11 for the power-off name. A changed pointer returns 6
and a failed `puts` returns 7. The client does not start an application,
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

The rebuild checks that each of the four symbols binds to AppKit and that every
such bind is a zero-addend pointer in `__DATA,__got` or `__DATA,__const`. It
then compares the x86-64 Mach-O byte-for-byte with the included client (13,200
bytes; SHA-256 `f542fa77b8ab033404433ae2166c72a38b587d8a2c344f00700d2a324e419cdb`).
The tracked image has the following direct dependencies and binds:

| Ordinal | Library | Non-lazy | Lazy |
| --- | --- | --- | --- |
| 1 | AppKit | All four data exports above, each in both `__got` and `__const` | — |
| 2 | libobjc | `_objc_msgSend` | — |
| 3 | libSystem | `dyld_stub_binder` | `_puts`, `_strcmp` |

Each AppKit bind supplies the address of an exported slot, not the `NSString`
itself. The client dereferences those slots before the message sends and again
before printing success. No Foundation import ordinal or `NSString` class
reference is needed for these instance messages.
