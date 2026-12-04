# Process-local Carbon hot-key event

`event.macho` is an x86_64 C client built against the macOS 10.12 SDK. It
constructs a `kEventHotKeyPressed` event and reads its `EventHotKeyID` direct
object the way a hot-key handler would. It does not register a shortcut,
receive keyboard input, run an event loop, or launch Spectacle.

With no arguments, success prints `Carbon event: PASS` plus LF and exits 0.
A failed assertion returns silently; its exit code identifies the check in
[event.c](event.c). The client checks class/kind, exact and wildcard reads,
size-only discovery, a missing name, an uncoercible type, and replacement of
the value independently of the caller's storage. It drops the original Create
reference and reads the retained event after creating and releasing 1,024
other events; at most two events are live at once.

For a short buffer, the client offers four bytes of an eight-byte object and
checks that the other four remain untouched. On success it checks the copied
signature and the reported parameter size. `CarbonEventsCore.h` documents the
buffer bound and actual-size output, not a specific short-buffer error code;
the client does not interpret output parameters after an error.

## Rebuild and inspect

Use Clang/LLD 19.1.7 and the [AppKit sparse SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repo root:

```bash
work=.amp/in/orb-backup/apple-cli
git -C "$work/apple-sdks" sparse-checkout add MacOSX10.12.sdk/System/Library/Frameworks/Carbon.framework
bash fixtures/darwin-carbon-event/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/carbon-event"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/carbon-event/event.macho"
```

The script compares the result byte-for-byte with the included image (13,008
bytes; SHA-256 `3ca11f71415e668af01b501982eb56c9c0bb19b6bc9caf492363425e05b56743`).
Its only dylib dependencies, in load-command order, are:

1. `/System/Library/Frameworks/Carbon.framework/Versions/A/Carbon` — all
   seven event functions bind to the umbrella, not directly to HIToolbox.
2. `/usr/lib/libSystem.B.dylib` — `_puts` and `dyld_stub_binder`.

The SDK headers and link stubs are build inputs only.
