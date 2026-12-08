# AXValue payloads and lifetime

`axvalue.macho` is an x86_64 console client compiled from [axvalue.c](axvalue.c)
against the macOS 10.12 SDK. It requires no arguments, stdin, running GUI,
Space headers or custom entry point. Success writes `AXValue: PASS` plus LF
to stdout, leaves stderr empty and exits 0. Failures return silently:

| Exit | Failed check |
| --- | --- |
| 1 | Nonzero AXValue type ID or rejection of `kAXValueTypeIllegal`. |
| 2–5 | CGPoint, CGSize, CFRange or AXError round trip, respectively. |
| 6 | CGRect creation or identity of the reference returned by `CFRetain`. |
| 7 | Requesting CGSize from a CGRect must return false and leave the destination unchanged. |
| 8 | A temporary CGRect failed to round-trip during churn. |
| 9 | The retained CGRect did not preserve its original type and payload. |
| 10 | The desktop-icon or cursor window level did not match the signed result observed on macOS 27.2. |
| 11 | A Space launch with the `untrusted` argument reported accessibility trust. |
| 12–14 | An application reference had the wrong type, lifetime, pid, or invalid-pid error. |

Each round trip compares both type queries, the returned bytes and the bytes
beyond the payload. After releasing the original Create reference, the client
keeps its extra retain across 1,024 distinct temporary CGRects created and
released one by one. Their payloads alone total 32 KiB; at most two objects
must be live at once. The client mutates the original source rectangle as it
goes, so keeping a pointer to the caller's storage does not suffice.

## Rebuild

Use Clang/LLD 19.1.7 and the [darwin-appkit sparse SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-axvalue/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/axvalue"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/axvalue/axvalue.macho"
```

The script compares the linker output directly to the included image (13,416
bytes, SHA-256 `3d07aaa31d2c1bfea140ba432066d72728addea4c63846a679ae09a09e020dc2`).
The image names `/usr/lib/dyld` and has these three load commands in order:

| Ordinal | Install name | Bound symbols |
| --- | --- | --- |
| 1 | `/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation` | `_CFGetTypeID`, `_CFRetain`, `_CFRelease` |
| 2 | `/System/Library/Frameworks/ApplicationServices.framework/Versions/A/ApplicationServices` | `_AXValueCreate`, `_AXValueGetTypeID`, `_AXValueGetType`, `_AXValueGetValue`, `_CGWindowLevelForKey`, `_AXUIElementCreateApplication`, `_AXUIElementGetPid`, `_AXUIElementGetTypeID`, `_AXIsProcessTrustedWithOptions` |
| 3 | `/usr/lib/libSystem.B.dylib` | `_puts`, `dyld_stub_binder` |

Only `dyld_stub_binder` is an ordinary (non-lazy) bind. By default LLD turns
the SDK's window-level re-export into a direct CoreGraphics dependency.
`-no_implicit_dylibs` retains the ApplicationServices ordinal used for this
symbol by Sparkle (2 here, 12 in Sparkle). Linking CoreFoundation first keeps
its own three imports direct. The build checks the actual lazy bind table.

The guest gate supplies libSystem (21), ApplicationServices (28) and
CoreFoundation (29). Without CoreGraphics (22), binding must fail before
entry; adding only kind 22 must make both launches pass. No Apple framework
implementation is bundled. The app reference preserves even a nonexistent
positive pid. Pid zero produces a reference whose pid query returns
`kAXErrorInvalidUIElement` and writes -1. The `untrusted` argument also checks
the guest's no-prompt trust query. None of these calls can inspect a window.

## Dispatch worker

[`worker.macho`](worker.c) links ApplicationServices and libSystem without
CoreFoundation. Main and a dispatch worker each create 32 distinct points,
keep the Create references alive, then read back the other thread's points.
The worker also checks that it has no accessibility trust. Two launches in
the same boot must each print `AXValue worker: PASS` and exit 0: the second
needs all 64 slots back. Removing the worker tag from ApplicationServices or
its mapped CoreGraphics re-export must refuse the executable before entry.

`unused.macho` links the same object file with SystemConfiguration as its
first required library, ahead of the two libraries it calls. It must refuse
launch if SystemConfiguration is absent. With the key-only provider present,
it must pass without its NSString runtime: no reference uses ordinal one.
