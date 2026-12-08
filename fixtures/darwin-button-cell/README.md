# Button-cell actions on the guest

`probe.m` is an x86_64 Mach-O client compiled against the macOS 10.12 SDK.
It uses the same AppKit provider as the projected nib window. Run it with
freshly built providers and the unmodified Spectacle 1.2 startup nib:

```sh
bash fixtures/darwin-button-cell/check.sh "$MACOSX10_12_SDK" "$SPECTACLE_NIB" \
    "$KERNEL_BIN" "$DARWIN_PROVIDERS" "$out"
```

The first guest run sets `target` and `action` on an `NSButtonCell`. Calling
`performClick:` on the owning `NSButton` sends `acceptPage:` to the compiled
receiver with the button as its argument. Replacing the cell switches the
action to `rejectPage:`. The detached cell can no longer change that route.
The probe checks property attributes and method encodings, zeroing of a weak
target, `setCell:nil`, and clearing `controlView` when the button dies. A second
guest run attempts to give the same cell to two live buttons and exits 127.

The guest also reads the original archive from the packaged Resources directory.
It takes the cell, parent, target, and connector from the decoded plan. For
`openSystemPreferences:`, the framework now resolves both the source cell and
the sender button. The target is `SpectacleAppDelegate`, which the SDK probe
does not contain. Preflight reports that target's UID and leaves the output
untouched. The probe does not load Spectacle or call its delegate.

The supported relationship is a concrete `NSButtonCell` owned by one button
in the main guest context. The button and cell share action and target state.
The button retains its cell; the cell does not retain its `controlView`.
This does not implement cell drawing, arbitrary cell subclasses or factories,
direct `-[NSCell performClick:]`, or materialization of the full startup plan.
