# AppKit alert text

[alert.m](alert.m) probes the `NSAlert` allocation and text properties used by
Spectacle's Sparkle updater. It calls `[[NSAlert alloc] init]` twice and checks
that both alerts start with non-nil empty `messageText` and `informativeText`,
as measured on macOS 27.2. It sets the four fields to distinct immutable
AppKit strings, replaces the first alert's message and the second alert's
informative text, and checks all four after each replacement. It compares
the NUL-terminated bytes from `UTF8String`, not NSString object identity.

To distinguish copy from assignment or retain, the client passes one guest
`NSString` subclass instance to both setters. Its `copyWithZone:` copies its
current backing string. The backing value changes between the sets and again
before readback: the source must now read `recycle`, but the alerts must still
return their respective earlier values. This tests the snapshot behavior seen
when mutating the input on macOS 27.2. It does not measure retain counts,
allocate a CF object, use CF literals, or show a dialog.

Success prints `AppKit alert text: PASS` and returns 0. Exit 1 means a nil or
duplicate alert; 2 means initial text mismatch; 3 or 4 means at least one
property was wrong after the first or second replacement; 5 means `puts` failed.
Exit 6 means a default was nil or nonempty; 7 means the guest string could
not be created; 8 means the source change or a snapshot check failed.

## Rebuild and inspect

Use Clang and LLD 19.1.7 with the [macOS 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```bash
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/darwin-alert/rebuild
bash fixtures/darwin-alert/rebuild.sh "$sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind --section=__TEXT,__objc_methname "$out/alert.macho"
sha256sum "$out/alert.macho"
```

The script compares the rebuilt x86-64 Mach-O with [alert.macho](alert.macho)
byte for byte (18,632 bytes; SHA-256 `aac71b5d8e3e6608b43e34329ad27e4feab6abd5bcb1c1a63f9646b17fc6f629`).
The executable's direct imports are:

| Ordinal | Library (Space boot kind) | Non-lazy binds | Lazy binds |
| --- | --- | --- | --- |
| 1 | libobjc (24) | `_objc_msgSend`, `_OBJC_METACLASS_$_NSObject`, `__objc_empty_cache` | — |
| 2 | Foundation (23) | `_OBJC_CLASS_$_NSString`, `_OBJC_METACLASS_$_NSString` | — |
| 3 | AppKit (27) | `_OBJC_CLASS_$_NSAlert`, `_NSApplicationDidBecomeActiveNotification`, `_NSApplicationWillTerminateNotification`, `_NSWorkspaceWillPowerOffNotification`, `_NSWorkspaceRecycleOperation` | — |
| 4 | libSystem (21) | `dyld_stub_binder` | `_puts`, `_strcmp` |

The NSAlert class reference binds in `__DATA,__objc_classrefs`; the AppKit
string imports bind in `__DATA,__got` and point to exported NSString pointer
slots. Link libobjc first so the guest subclass's `NSObject` metaclass import
binds there rather than through the SDK's CoreFoundation re-export. The
client needs no CoreFoundation provider (kind 29).
