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

**Object ownership.** A detached menu supports up to 64 ordered items. It
retains each member and clears the non-owning item-to-menu link on removal or
teardown. An item copies its title and key equivalent and does not own its
action target. Dispatch retains its sender through the callback: the fixture
removes the last menu-owned reference inside a handler, then reads the still
live sender. Duplicate ownership and invalid indices stop only that launch.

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
release executable nor its Sparkle dylib carries that selector string. An
unmodified release needs selector lookup in the selected provider as well as
the submenu behavior; a pointer into the nib is not a registered selector.
The one-command projection separately exercises
the real File's Owner `terminate:` action; it refuses ambiguous, disabled,
separator, submenu and incompatible-target rows. Neither program claims full
nib startup or termination negotiation with a delegate.
