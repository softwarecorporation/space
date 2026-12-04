# Two legacy WebViews, no page load

[webview.m](webview.m) uses the original macOS 10.12 SDK `<WebKit/WebView.h>`.
It allocates two `WebView` instances and initializes each with a different
`NSRect` and nil frame and group names. The SDK declares `WebView : NSView`;
the client checks that relationship at runtime, then reads each inherited
`frame`. On x86_64 the initializer takes the 32-byte rectangle on the stack;
`-frame` uses `_objc_msgSend_stret` with caller-provided result storage.
All four coordinates must match exactly for both receivers.

The test checks both `assign` delegate properties using two distinct objects
owned by the client (`[NSObject new]`, no ARC, held until process exit).
It checks that writing one view leaves the other untouched, stores opposite
delegate pairs on the two views, clears one slot on each, and reads the slots
and geometry again after reassignment. No delegate receives a callback. The
test does not open a window, render content, navigate, or implement WebKit.

## Runtime acceptance

Launch `webview.macho` **twice without arguments** in the same Space session.
Each launch must return 0 and print exactly `WebKit WebView: PASS` followed by
LF. Both views start with nil delegates and exit with non-nil delegates, so
the second invocation checks fresh state after relaunch.

| Exit | Failed check |
| ---: | --- |
| 1 | Named classes and `WebView`'s immediate superclass. |
| 2 | Two distinct, non-nil instances of the expected class. |
| 3 | Initial frame of either view. |
| 4 | A fresh delegate slot is not nil. |
| 5 | Could not obtain two distinct delegate objects. |
| 6 | Assignments did not preserve separate slots on both receivers. |
| 7 | Clearing a slot failed or changed an untouched slot. |
| 8 | Reassignment failed or the geometry changed. |
| 9 | Writing the success message failed. |

With **any extra argument**, the client checks construction and geometry, then
sends `-mainFrame` to the first view. Space should refuse this unsupported
message at dispatch. Require the runtime's refusal, not merely a nonzero
exit: if the call returns (even nil), the client returns **10** without the
success marker. This negative mode is not a test of Apple's own WebKit.

## Rebuild and inspect

Use Clang/LLD 19.1.7 and the [AppKit sparse SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```bash
work=.amp/in/orb-backup/apple-cli
git -C "$work/apple-sdks" sparse-checkout add \
  MacOSX10.12.sdk/System/Library/Frameworks/{CoreData,CoreImage,CoreVideo,IOSurface,Metal,OpenGL,QuartzCore,WebKit}.framework
bash fixtures/darwin-webview/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/webview-rebuild"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/webview-rebuild/webview.macho"
```

The rebuild compares the executable byte-for-byte with [webview.macho](webview.macho):
13,512 bytes, SHA-256 `7d3b7d529a2dda591329de317010f8beab278b9483a29c934d0589e9fd029637`.
The three direct dependencies in ordinal order are libobjc, WebKit and
libSystem. The `NSObject` class import binds to libobjc; the `WebView` class
import binds to WebKit via its SDK re-export of WebKitLegacy. Looking up
`NSView` by name requires no direct AppKit link. No bind is rewritten and no
SDK header, stub or framework implementation is shipped with this fixture.
