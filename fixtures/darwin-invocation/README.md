# NSInvocation with copied BOOL arguments

`invocation.macho check` gets the `mark:` signature by sending `class` to a live
`Mark` instance, then `instanceMethodSignatureForSelector:` to the returned
class, as Sparkle does. It gets the `mark:second:` signature via `[Mark class]`.
Both class messages must return the concrete subclass reported by
`object_getClass(left)`. The signatures must have three and four arguments,
respectively, counting `self` and `_cmd`. Asking for `new` must return nil: it is a class method,
not an instance method. The two supported methods have the x86_64 encodings
`v20@0:8c16` and `v24@0:8c16c20`, the same as Sparkle's
`installWithToolAndRelaunch:` and `installWithToolAndRelaunch:displayingUserInterface:`.
The fixture does not load Sparkle or run an installer.

Two live invocations take different selectors, targets and argument bytes. The
client overwrites both source bytes **before** sending `invoke`. In round one
the binary method receives `(YES, NO)` on the right target and the unary method
receives `NO` on the left. Round two swaps targets and inverts those inputs.
After each send the client checks both targets' accumulated state, so a skipped
dispatch, wrong receiver, swapped arguments or deferred argument copy fails.

## CLI contract

Run `darwinrun invocation MODE` once per row. Compare the client lines including
their trailing newline; exit 127 without the corresponding probe line does not
count as a refusal. Repeat `check` after the refusals in the same boot.

| Mode | Expected client output | Exit |
| --- | --- | ---: |
| `check` (Space or macOS) | `NSInvocation: PASS` | 0 |
| `bounds` (Space only) | `NSInvocation: testing index 3` | 127 |
| `unsupported` (Space only) | `NSInvocation: testing int argument` | 127 |
| `mismatch` (Space only) | `NSInvocation: testing mismatched selector` | 127 |
| Missing, extra or unknown mode | None | 64 |

`bounds` sends `setArgument:atIndex:` with index 3 on a valid unary invocation;
its only explicit argument is at index 2. `unsupported` requests a real
`void(int)` method (`v20@0:8i16`): it has the supported arity but not the
supported argument type. The guest must refuse it, not dispatch it as a BOOL.
`mismatch` starts with a valid BOOL invocation, switches its selector to
`markInteger:`, and copies a BOOL at index 2. It prints its line only after
setup succeeds, immediately before `invoke`, which must refuse the mismatch.
If any refusal probe returns, it prints `NSInvocation: refusal probe returned`
and exits 90. No client path returns 127. These probes test Space's limited
provider, not native Foundation error behavior.

## Rebuild and inspect

Use Clang and LLD 19.1.7 with the [pinned 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect).
From the repository root:

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/invocation/fixture/rebuilt
bash fixtures/darwin-invocation/rebuild.sh "$sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind --objc-meta-data "$out/invocation.macho"
```

The rebuild compares the x86_64 PIE byte-for-byte with the included executable.
For Space, package it with libSystem (21), Foundation (23), libobjc (24) and
CoreFoundation (29). The SDK emits these library ordinals and imports:

| Ordinal | Library | Undefined symbols |
| ---: | --- | --- |
| 1 | libobjc | `_objc_msgSend`, `_object_getClass`, `_OBJC_CLASS_$_NSObject`, `_OBJC_METACLASS_$_NSObject`, `__objc_empty_cache` |
| 2 | Foundation | None directly |
| 3 | CoreFoundation | `_OBJC_CLASS_$_NSInvocation` |
| 4 | libSystem | `_puts`, `_strcmp`, `dyld_stub_binder` |

`NSMethodSignature` is obtained by a message, not by importing its class.
