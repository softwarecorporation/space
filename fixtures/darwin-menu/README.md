# Menu command projection

`MenuProbe` is an SDK-linked x86_64 executable. It builds a detached `NSMenu`
and `NSMenuItem` using AppKit sends, not host objects or a rendered menu. It is
not the Spectacle executable. The release nib is supplied separately.

```sh
bash fixtures/darwin-menu/check-qemu.sh "$SDK" \
  "$SPECTACLE_APP/Contents/Resources/Base.lproj/Spectacle.nib" "$KERNEL_BIN" "$out"
```

The check verifies the SHA-256 of the Spectacle 1.2 archive, builds the guest
libraries and SDK client from source, packages via `pack-sci-image.py`, and
compares the QEMU serial transcript. `KERNEL_BIN` is a source-built Space
kernel. The original nib is never rewritten.

**What runs.** The probe's opt-in reader follows the root `delegate` outlet,
then that delegate's `statusItemMenu` outlet. It checks the menu class, item
array order, item class and backlink. It joins control connectors to those
members by UID, not title: the Quit *button* elsewhere in this archive uses the
same selector. For the selected command it reads the archived strings and
destination. It requires the actual destination to be File's Owner before
binding the live shared application. It does not substitute a mock delegate.

The probe prints the **source** menu UID 14, index 32 of 33, item UID 142 and
target UID 2. It constructs a **one-item** menu using `Spectacle Status Item`,
`Quit Spectacle`, the archived key equivalent, and `terminate:`. It then calls
`performActionForItemAtIndex:0`. An observer receives
`NSApplicationWillTerminateNotification` with `NSApp` as sender before the
guest exits. Asking `NSApplicationMain` to launch the same full archive
instead still exits 127. No windows, unbound delegate objects, other 32 menu
items, accessibility actions, or startup outlets are silently instantiated.

**Synchronous Quit.** Three programmatic launches use the shared application
and an independent notification-center observer:

- `delegate`: a delegate with neither shutdown hook does not veto Quit. The
  observer receives the will-terminate notification once, followed by exit 0.
- `delegate-sync`: `applicationShouldTerminate:` receives `NSApp`, not the
  menu item passed to `terminate:`. It first returns `NSTerminateCancel`;
  control returns to the caller without a notification. On the second request
  it returns `NSTerminateNow`. The delegate's `applicationWillTerminate:` and
  the independent observer each receive `NSApplicationWillTerminateNotification`
  exactly once with `NSApp` as its object, then the guest exits 0. Nested
  `terminate:` calls during the decision and will-terminate callback must
  return without restarting shutdown. The check does not require a particular
  delivery order between delegate and observer.
- `delegate-later`: the same delegate explicitly returns `NSTerminateLater`.
  The guest must exit 127 without notifying either recipient. Deferred replies
  (`replyToApplicationShouldTerminate:`) are not implemented by this slice.

The x86_64 macOS 10.12 SDK declares `NSApplicationTerminateReply` as an
`NSUInteger` enum (Cancel = 0, Now = 1, Later = 2), not `BOOL`. The compiled
delegate method encodings are `Q24@0:8@16` for `applicationShouldTerminate:`
and `v24@0:8@16` for `applicationWillTerminate:`.

**Object ownership.** A detached menu supports up to 64 ordered items. It
retains each member and clears the non-owning item-to-menu link on removal or
teardown. An item copies its title and key equivalent and does not own its
action target. Dispatch retains its sender through the callback: the fixture
removes the last menu-owned reference inside a handler, then reads the still
live sender. Duplicate ownership and invalid indices stop only that launch.

**Key equivalents.** An item copies a replacement key before releasing its old
one, including on self-assignment. An empty string clears the key. The item
stores its own `NSEventModifierFlags`; the default is Command, and setting
zero clears the modifiers without changing the key. The `shortcuts` SDK
control checks both properties across an autorelease-pool drain and observes
the real strings' releases on replacement and item teardown.

`loaded.m` calls `NSApplicationMain` on the unmodified archive with SDK test
classes, not the signed executable. After launch it locates all 20 menu-item
outlets by identity, writes a distinct key/mask pair to each and reads every
pair back. This checks state only; it neither registers a hotkey nor handles
keyboard events. Run the same gate with `ZLIB_DIR` set to the pinned zlib
checkout to exercise the catalog-enabled AppKit build.

**Detached tree.** The same check boots a second SDK executable (`state.m`).
It reads the packaged original nib in the guest and inspects the plan through
two `NSMenu` objects and 35 distinct `NSMenuItem` objects. It compares each
member's identity, ordinal, title, key, signed tag, separator flag and enabled
state against the source. Ten separators are disabled and three tags are −1.
The item at index 3 of the root owns a two-item submenu. Its inline action's
target is this exact submenu, not the root or a substitute responder.

Each item retains its submenu. `supermenu` and `parentItem` reflect the live
tree after attachment, removal, reparenting and teardown. Sharing a submenu
or making a cycle aborts the launch. Disabled items and separators never
send their command; an enabled leaf sends `sendAction:to:from:` with its own
identity. The SDK probe turns off `autoenablesItems` to change enabled state
on an attached item; archive flags are set before attachment.

**Limits.** These are programmatic checks, not menu tracking, auto-validation,
display, localization, or a general nib unarchiver. The detached tree does not
bind its 24 ordinary commands, install the standard `NSMenuCheckmark` and
`NSMenuMixedState` images, or open the submenu: invoking `submenuAction:` in
this provider fails closed. The probe has `@selector(submenuAction:)` in its
own executable, so Foundation can resolve the archived name. Neither the
release executable nor its Sparkle dylib carries that selector string.
AppKit main-nib startup can use its own `NSMenu` method's immutable selector
in this case; it does not register pointers into the archive or open a submenu.
The one-command projection separately exercises
the real File's Owner `terminate:` action; it refuses ambiguous, disabled,
separator, submenu and incompatible-target rows. It does not run the release
application's delegate or implement full nib startup.
