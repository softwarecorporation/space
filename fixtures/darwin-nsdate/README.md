# NSDate and CFDate bridging

Run the x86_64 executable on macOS from the repository root:

```sh
fixtures/darwin-nsdate/nsdate.macho check
fixtures/darwin-nsdate/nsdate.macho unsupported
```

With this executable selected as the Space Darwin guest, the corresponding
shell commands are `darwinrun date check` and `darwinrun date unsupported`.

`check` creates a CFDate at −19.375 seconds with `CFDateCreate(NULL, ...)`
(the default allocator) and an NSDate at +43.25 seconds with
`+dateWithTimeIntervalSinceReferenceDate:`. Both objects must have the type
that `CFDateGetTypeID()` returns. The client reads the CF object through
`-timeIntervalSinceReferenceDate` and the Objective-C object through
`CFDateGetAbsoluteTime`. `-timeIntervalSinceDate:` must return +62.625
and −62.625 when the client swaps the receiver and argument.

On success, `check` exits 0 and writes these three lines, each ending in LF:

```text
-63114076800
63113904000
NSDate: PASS
```

The first two lines are the actual whole seconds since 2001-01-01 00:00:00 UTC
from `+distantPast` and `+distantFuture`, in that order. The client uses `puts`
instead of `printf`. It prints the values before comparing them with the
[Foundation reference values](https://github.com/swiftlang/swift-foundation/blob/main/Sources/FoundationEssentials/Date.swift).
A mismatch exits 7 without the pass line.

This executable printed the same three `check` lines on macOS 27.2 and Space.
`unsupported` sends `+[NSDate date]`: macOS printed `NSDate date returned` and
exited 90. The Space guest has no wall-clock binding and exited 127 without
that marker. Missing, extra, or unknown arguments exit 64 without output.

## Rebuild and inspect

Use Clang and LLD 19.1.7 with the
[pinned macOS 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-nsdate/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/nsdate-rebuild"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/nsdate-rebuild/nsdate.macho"
```

The script compares its output byte-for-byte with `nsdate.macho`. The thin
x86_64 PIE has these load commands and imports:

| Ordinal | Library | Imports |
| ---: | --- | --- |
| 1 | libobjc | `_objc_msgSend` |
| 2 | Foundation | None |
| 3 | CoreFoundation | `_OBJC_CLASS_$_NSDate`, `_CFDateCreate`, `_CFDateGetAbsoluteTime`, `_CFDateGetTypeID`, `_CFGetTypeID`, `_CFRelease` |
| 4 | libSystem | `_puts`, `_strcmp`, `dyld_stub_binder` |
