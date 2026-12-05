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

The script compares the linker output directly to the included image (13,088
bytes, SHA-256 `0141fc59e9537e8c504a5aa25360bcce82269f0e70d87fa9a8cdf5ff1dae1cd0`).
The image names `/usr/lib/dyld` and has these three load commands in order:

| Ordinal | Install name | Bound symbols |
| --- | --- | --- |
| 1 | `/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation` | `_CFGetTypeID`, `_CFRetain`, `_CFRelease` |
| 2 | `/System/Library/Frameworks/ApplicationServices.framework/Versions/A/ApplicationServices` | `_AXValueCreate`, `_AXValueGetTypeID`, `_AXValueGetType`, `_AXValueGetValue`, `_CGWindowLevelForKey` |
| 3 | `/usr/lib/libSystem.B.dylib` | `_puts`, `dyld_stub_binder` |

Only `dyld_stub_binder` is an ordinary (non-lazy) bind. By default LLD turns
the SDK's window-level re-export into a direct CoreGraphics dependency.
`-no_implicit_dylibs` retains the ApplicationServices ordinal used for this
symbol by Sparkle (2 here, 12 in Sparkle). Linking CoreFoundation first keeps
its own three imports direct. The build checks the actual lazy bind table.

The guest gate supplies libSystem (21), ApplicationServices (28) and
CoreFoundation (29). Without CoreGraphics (22), binding must fail before
entry; adding only kind 22 must make both launches pass. No Apple framework
implementation is bundled. This fixture tests value boxing and a level query,
not AXUIElement, accessibility permissions or window management.
