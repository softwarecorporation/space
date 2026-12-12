# NSApp, the NSApplication singleton, and its delegate

[appkit.m](appkit.m) uses the macOS 10.12 SDK's `NSApplication.h`, which
declares the `NSApp` variable, `+sharedApplication`, and the nullable, `assign`
delegate property. The client reads and writes `NSApp` through its address and
sends ordinary Objective-C messages. It does not link the Space implementation.
The delegate is the class object returned
by `objc_getClass("NSApplication")`. It outlives every send. No allocation,
callback, retain/release, or window-system startup is needed for this test.

## Run twice

With `appkit.macho` selected and the three providers below present, run
`darwinrun appkit` twice in the same Space session. Each invocation must
return 0, write exactly `AppKit delegate: PASS` followed by LF to stdout,
and leave stderr empty. On a failed check, the client prints nothing and
returns the indicated status:

| Status | Check |
| --- | --- |
| 1 | Two linked-class sends of `+sharedApplication` return the same non-nil object. |
| 2 | Its delegate is initially nil, even after a previous successful launch. |
| 3 | Sending `+sharedApplication` to the dynamically looked-up class returns that same object. |
| 4 | Setting the delegate and immediately reading it returns the supplied object. |
| 5 | Asking for the singleton again does not reset the delegate. |
| 6 | Assigning nil clears the slot. |
| 7 | Reassigning the delegate works. The client deliberately exits with this value still set. |
| 8 | `NSApp` is nil before the first message, even though the previous launch left it set. |
| 9 | Immediately after the first `+sharedApplication`, `NSApp` equals the returned pointer. |
| 10 | The object read from `NSApp` is still the singleton and reports the assigned delegate. |
| 11 | The guest writes nil to `NSApp` and reads nil back. |
| 12 | The guest restores the saved pointer and reads it back before sending any further message. |

## Provider boundary

[darwin-appkit.asm](../../services/darwin-appkit.asm) keeps its RX header
at `0x50004000` and its `AKT4` RX body at `0x50182000`. Its `SPDYLIB1` header has no startup entry. It exports the
`NSApplication` class and metaclass as well as `NSResponder` and `NSView`.
`NSApplication` inherits from `NSResponder`, which inherits from libobjc's
`NSObject`. The instance methods `-delegate` and `-setDelegate:` and the
class method `+sharedApplication` are distinct: a class send of `setDelegate:`
must not resolve to the instance method.

The loader must provide a private, initially zeroed RW/NX page at `0x50005000`
for each launch. The singleton starts at byte 0 (class pointer); its delegate
is at byte 8. AppKit's `_NSApp` data export names the pointer slot at byte 24
(`0x50005018`), before the allocation arena. It names neither the singleton
nor its class. `+sharedApplication` must publish the singleton address in that
slot and return it without clearing the delegate on later calls.
This singleton does not use the generic allocator. There is no
`NSApplicationMain`, event loop, delegate notification, or asynchronous
ownership guarantee.

## Rebuild and inspect

Use Clang and LLD 19.1.7 and the macOS 10.12 SDK at revision
`041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. Starting with the [sparse SDK
checkout for ppt](../darwin-cli/README.md#rebuild-and-check), run:

```bash
sdks=.amp/in/orb-backup/apple-cli/apple-sdks
out=.amp/in/orb-backup/nsapp-fixture
git -C "$sdks" sparse-checkout add \
  MacOSX10.12.sdk/System/Library/Frameworks/{AppKit,ApplicationServices,CFNetwork,CoreFoundation,CoreGraphics,CoreServices,CoreText,DiskArbitration,Foundation,IOKit,ImageIO,Security}.framework \
  MacOSX10.12.sdk/System/Library/PrivateFrameworks/UIFoundation.framework
bash fixtures/darwin-appkit/rebuild.sh "$sdks/MacOSX10.12.sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/appkit.macho"
sha256sum "$out/appkit.macho"
```

The rebuild compares the resulting Mach-O byte-for-byte with the included
binary (12,968 bytes; SHA-256 `473bf2f167c0467276e5809a2db1f7436323878f2006411184543a147e785ed8`).
`LC_MAIN.entryoff` is `0x750`. The image names `/usr/lib/dyld` and links:

| Ordinal | Dependency | Imports |
| --- | --- | --- |
| 1 | `/System/Library/Frameworks/AppKit.framework/Versions/C/AppKit` | `_NSApp` (non-lazy pointer bind, `__DATA,__got` at `0x100002008`, addend 0); `_OBJC_CLASS_$_NSApplication` (`__DATA,__objc_classrefs` at `0x100002028`) |
| 2 | `/usr/lib/libobjc.A.dylib` | `_objc_msgSend` (GOT), `_objc_getClass` (lazy) |
| 3 | `/usr/lib/libSystem.B.dylib` | `dyld_stub_binder` (GOT), `_puts` (lazy) |

The other SDK frameworks satisfy transitive includes and SDK link-stub
re-exports. They are not dependencies of the resulting executable. Using a
class object as the delegate instead of defining a subclass avoids importing
the NSObject metaclass from CoreFoundation; no bind records were removed or
rewritten. The fixture does not ship Apple headers, stubs, or framework code.
