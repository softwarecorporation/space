# AppKit controllers before nib loading

`view-controller.macho check` exercises a programmatic `NSViewController`
subclass. The first read calls `loadView` and `viewDidLoad`, and a read inside
the callback returns the same view. A second controller keeps that view alive
after the first controller releases it. Only replacement and final release
retire the two views. The client prints `NSViewController: PASS` and exits 0.
On Space `nib` requests the unsupported default loader and exits 127. Run
`check` again to verify that the next activation starts cleanly.

## NSWindowController

This x86_64 SDK client exercises the `initWithWindowNibName:owner:` **super
send** used by Sparkle's `SUWindowController`. It does not run Sparkle or
allocate an `NSWindow`.

Run `./window-controller.macho check` on an x86_64-capable Mac, or
`darwinrun window check` with this image selected in Space. The expected
output is `NSWindowController: PASS`, exit 0. The macOS 10.12 SDK's
`AppKit/NSWindowController.h` distinguishes two meanings of “loaded”:

- `initWithWindow:nil` has no nib to load: `isWindowLoaded` is **YES**, even
  though `windowNibName` and `window` are nil.
- A controller initialized with a nib name has not loaded that nib yet:
  `isWindowLoaded` is **NO**. Reading `windowNibName` and `owner` does not
  force loading. The client checks two separate names by their string values
  and two owners by object identity, then rechecks the no-nib controller.
  Both owners stay alive; the SDK specifies that the controller does not
  retain the owner, but this fixture does not measure retain counts.

In `check`, the client retains the subclass instance a second time. It must
remain usable after one release and run its `dealloc` override exactly once
on the final release. The override calls `[super dealloc]`.

`force` runs the nib and owner checks, then writes this line directly to stdout just
before sending `window` to the nib-backed subclass:

```text
NSWindowController: sending window for SpaceMissingFirst
```

On macOS 27.2 the original nib and owner checks passed. In `force`, AppKit
reported that it could not load `SpaceMissingFirst`, returned nil, and the
client printed `NSWindowController: window returned` and exited 0. Space does not implement
window-controller nib loading: the QEMU gate requires the pre-send marker,
exit **127**, **no** return marker, then a successful `check` in the same
boot. No client code returns 127. Neither path tests displaying a window.

## Rebuild

Use Clang/LLD 19.1.7 and the [pinned macOS 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/window-fixture/rebuild
bash fixtures/darwin-window-controller/rebuild.sh "$sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/window-controller.macho"
```

The rebuild compares the linked image byte-for-byte with the included PIE
(14,296 bytes, SHA-256 `4fba19b9023a16375910d11bf214ae27b751b3c2cd55abbbaca1e26d0ee0b36c`).
The client links against unmodified SDK stubs. AppKit supplies the
`NSWindowController` class and metaclass, libobjc supplies
`objc_msgSendSuper2`, and CoreFoundation supplies the constant-string class
reference. There is no `NSWindow` class import. Libobjc comes first on the
link line so the subclass's `NSObject` metaclass binds to libobjc, as in
the [NSView fixture](../darwin-view/README.md).
