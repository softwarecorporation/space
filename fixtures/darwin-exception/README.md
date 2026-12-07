# NSException construction, type matching and raise

Run `fixtures/darwin-exception/exception.macho` with one argument per launch.
Use the same binary and arguments on macOS and as a Space Darwin guest.

| Argument | Platform | Expected output | Outcome |
| --- | --- | --- | --- |
| `check` | Both | `NSException: PASS` followed by LF on stdout | Exit 0 |
| `match` | Both | `NSException match: PASS` followed by LF on stdout | Exit 0 |
| `raise` | Space | Exactly `Update for Atlas stopped at 75%.` followed by LF as the guest diagnostic; no client stdout | Exit 127 |
| `raise` | macOS | No client stdout; the uncaught-exception diagnostic identifies `UpdateError` and the reason `Update for Atlas stopped at 75%.` | Abnormal termination; do not require exit 127 or compare Apple's full diagnostic |
| Missing, extra or unknown argument | Both | None | Exit 64 |

Before `match` was added, the fixture passed `check` on macOS 27.2; `raise` reported that reason and
aborted (shell status 134). On Space under QEMU, `check`, `raise`, then `check`
returned 0, 127, then 0 in a single boot. Neither raise returned to the caller.

`check` constructs two exceptions with `+exceptionWithName:reason:userInfo:`
before reading either one. They must be non-nil and have different addresses.
Each must return its own name and reason. The first exception's `userInfo`
must contain one entry, `stage` → `decode`; the second's must be nil, not an
empty dictionary.

`raise` sends the variadic class message `+raise:format:` directly, passing
`Atlas` as an NSString argument to `%@` and `%%` for the literal percent sign.
The client does not print the reason, install a handler, catch, or unwind.
If the send returns, the client prints `NSException raise returned` and exits
90. That marker must never appear on either platform. On Space, exit 127
without the formatted diagnostic is also a failure.

## What `match` tests

`match` reads the imported Objective-C [typeinfo records and vtable](https://github.com/apple-oss-distributions/objc4/blob/fb265098298302243cd7eeaa1f63f0ba7786dd9a/runtime/objc-exception.mm#L168-L200).
Both records must point two words into `_objc_ehtype_vtable`. Their names
must be `NSException` and `id`; their classes must be `NSException` and nil.
The client then calls `can_catch` at slot 4 relative to the handler's address
point. Each call starts with an adjusted pointer aimed at a cell that holds
the object, and checks both the return value and the adjusted pointer:

| Handler | Thrown type / object | Result | Adjusted pointer after call |
| --- | --- | --- | --- |
| `NSException` | `NSException` | true | Object |
| `NSException` | `MatchException`, a native subclass | true | Object |
| `NSException` | `NSObject` | false | Object |
| `id` | `NSObject` | true | Object |
| Weak handler with nil class | `NSException` | false | Object |
| `id` | Foreign type with a different vtable | false | Original cell |

The weak and foreign records model the inputs to the [objc4 matcher](https://github.com/apple-oss-distributions/objc4/blob/fb265098298302243cd7eeaa1f63f0ba7786dd9a/runtime/objc-exception.mm#L416-L462);
they do not exercise weak linking or C++ exceptions. No mode installs an
exception handler. `match` neither throws nor unwinds.

## Rebuild and inspect

From the repository root, with Clang and LLD 19.1.7 and the
[pinned macOS 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-exception/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/exception-rebuilt"
llvm-nm-19 -um "$work/exception-rebuilt/exception.macho"
llvm-objdump-19 --macho --bind "$work/exception-rebuilt/exception.macho"
llvm-objdump-19 --macho -d "$work/exception-rebuilt/exception.macho"
```

The rebuild compares the x86_64 PIE byte-for-byte against `exception.macho`.
With this SDK, `_OBJC_EHTYPE_$_NSException` and both the `NSException` class
and metaclass bind to CoreFoundation; `_OBJC_EHTYPE_id` and
`_objc_ehtype_vtable` bind to libobjc. `-dead_strip` removes the unused catch
record for `MatchException`; its thrown record is built at runtime. The
client imports no exception or unwind routines.
