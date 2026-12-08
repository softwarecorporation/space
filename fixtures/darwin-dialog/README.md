# Projecting a release nib window on Space

`DialogProbe` is a macOS SDK client, **not Spectacle**. It asks Space's AppKit
for a detached projection of a named delegate outlet. AppKit opens the probe's
own `Contents/Info.plist` and its selected main nib inside the Darwin guest.
The test uses the unchanged 17,432-byte `Base.lproj/Spectacle.nib` shipped in
Spectacle 1.2. The executable doesn't supply window coordinates, controls,
titles or selectors to the constructor; its literals are expected results.

```sh
bash fixtures/darwin-dialog/check-qemu.sh "$SDK" "$SPECTACLE_RELEASE_NIB" "$KERNEL_BIN" "$out"
```

Use the macOS 10.12 SDK, Clang/LLD 19 and a source-built Space kernel.
The script verifies the nib digest, builds the SDK client and providers, uses
the ordinary bundle packager, and checks the complete serial transcript.
`$out/dialog-serial.log` records the guest results. A separate reader check
renumbers the object table, changes the order and number of children, and
changes the Quit title and frame. It also rejects eight broken relationships
or values. Neither check rewrites the original nib.

The selected connector is `SpectacleAppDelegate.accessiblityAccessDialogWindow`
(the archived spelling). The window template is UID 147; its content view is
UID 152. All five ordered children are represented as Objective-C objects:

| UID | Class | Archived frame (x, y, w, h) | Value or action |
|---:|---|---|---|
| 154 | NSTextField | 129, 321, 522, 17 | Spectacle would like to control your windows using accessibility features. |
| 174 | NSTextField | 129, 295, 522, 17 | Grant access to this application in System Preferences. |
| 182 | NSButton | 213, 251, 212, 32 | Open System Preferences; cell 185 → delegate 9, `openSystemPreferences:` |
| 193 | NSButton | 425, 251, 147, 32 | Quit Spectacle; button → application owner 2, `terminate:` |
| 199 | NSImageView | −27, −383, 835, 653 | Named NSImage resource `Security & Privacy`; **no decoded image pixels** |

The window owns its content; the content's array owns the children. The test
retains a child across window release and observes its cleared superview. In
content coordinates `(500,278)` hits Quit; `(500,255)` hits the overlapping
image view; an out-of-bounds point hits nothing. `performClick:` on the Quit
hit dispatches the archived selector to `NSApp` and exits 0, including on
relaunch. These are **programmatic hits**, not pointer events. Trying the
Preferences action exits 127: its explicit archived target is uninstantiated,
not nil or a fabricated delegate.

This is not an `NSNib` unarchive or a general implementation of these classes.
The private class records stay in the checked AppKit body; no new public ABI
exports fit by aliasing unrelated symbols. Projection supports one layer of up
to 16 enabled controls, bounded integral geometry and printable ASCII strings.
The reader follows the cells for values and action connections, not arbitrary
font, color, appearance, drag, editing or localization state. It doesn't
install the window on an application delegate or treat a partial archive as
successful application startup. Ordinary `NSApplicationMain` on these bytes
still exits 127 before lifecycle callbacks.

**Presentation boundary:** the release delegate calls `runModalForWindow:`
after the accessibility trust check. The Darwin `--surface` interface tested
alongside this work only mapped a 64×16 pixel page and a damage/commit/destroy
ring; it didn't advertise a 780×360 surface or deliver focused seat events to
this client. This probe does not touch those pages, draw an invented dialog,
turn serial bytes into mouse events, or report a modal result. Calling the
unsupported modal selector exits 127. A full path also needs the release
`Assets.car` rendition for the named image, a renderer and an authorized
input/presentation loop. The original app and its delegate are not running.
