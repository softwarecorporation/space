# NSApplication singleton and delegate

[appkit.m](appkit.m) uses the macOS 10.12 SDK's `NSApplication.h`, which
declares `+sharedApplication` and the nullable, `assign` delegate property.
It sends ordinary Objective-C messages; it neither redeclares these methods
nor links the Space implementation. The delegate is the class object returned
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

## Provider boundary

[darwin-appkit.asm](../../services/darwin-appkit.asm) has a 4096-byte RX page
at `0x50004000`. Its `SPDYLIB1` header has no startup entry (offset 0) and two
page-relative data exports: `_OBJC_CLASS_$_NSApplication` at `0xa8` and
`_OBJC_METACLASS_$_NSApplication` at `0xd0`. Both have static x86_64 ObjC2
method lists. The class has exactly `-delegate` and `-setDelegate:`; the
metaclass has exactly `+sharedApplication`. Neither follows a superclass:
the NSResponder superclass chain is not implemented. In particular, a class send of
`setDelegate:` must not resolve to the instance method.

The loader must provide a private, initially zeroed RW/NX page at `0x50005000`
throughout the launch. `+sharedApplication` installs the class pointer in the
first word and returns the object's address; it does not clear the second
word. The instance methods read and write the second word of their receiver.
There is no generic allocation, `NSApplicationMain`, event loop, delegate
notification, or asynchronous ownership guarantee.

## Rebuild and inspect

Use Clang and LLD 19.1.7, NASM, and the macOS 10.12 SDK at revision
`041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. Starting with the [sparse SDK
checkout for ppt](../darwin-cli/README.md#rebuild-and-check), run:

```bash
work=.amp/in/orb-backup/apple-cli
git -C "$work/apple-sdks" sparse-checkout add \
  MacOSX10.12.sdk/System/Library/Frameworks/{AppKit,ApplicationServices,CFNetwork,CoreFoundation,CoreGraphics,CoreServices,CoreText,DiskArbitration,Foundation,IOKit,ImageIO,Security}.framework \
  MacOSX10.12.sdk/System/Library/PrivateFrameworks/UIFoundation.framework
bash fixtures/darwin-appkit/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/appkit"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/appkit/appkit.macho"
```

The rebuild compares the resulting Mach-O byte-for-byte with the included
binary (12,928 bytes; SHA-256 `85db785f37c8d692403e3753cde8448721b2c8b862fea3873acb3db803bfb821`).
`LC_MAIN.entryoff` is `0x750`. The image names `/usr/lib/dyld` and links:

| Ordinal | Dependency | Imports |
| --- | --- | --- |
| 1 | `/System/Library/Frameworks/AppKit.framework/Versions/C/AppKit` | `_OBJC_CLASS_$_NSApplication` |
| 2 | `/usr/lib/libobjc.A.dylib` | `_objc_msgSend` (GOT), `_objc_getClass` (lazy) |
| 3 | `/usr/lib/libSystem.B.dylib` | `dyld_stub_binder` (GOT), `_puts` (lazy) |

The other SDK frameworks satisfy transitive includes and SDK link-stub
re-exports. They are not dependencies of the resulting executable. Using a
class object as the delegate instead of defining a subclass avoids importing
the NSObject metaclass from CoreFoundation; no bind records were removed or
rewritten. The fixture does not ship Apple headers, stubs, or framework code.
