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

**Limits.** This is programmatic, enabled-item dispatch, not menu tracking,
display, localization, images, submenus or a general nib unarchiver. Text in
the projection is bounded ASCII; it reads the archive's `NS.string`, not a
localized replacement. The projection rejects ambiguous actions, separators,
disabled items, incompatible target UIDs and inline actions/submenus on the
selected row. Termination supports a windowless main-context application
without a delegate; it refuses unimplemented delegate negotiation.
