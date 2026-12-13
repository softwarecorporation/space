# Running an AppKit modal on Space

`DialogProbe` is a macOS SDK client, **not Spectacle**. It asks Space's AppKit
for a detached projection of a named delegate outlet. AppKit opens the probe's
own `Contents/Info.plist` and its selected main nib inside the Darwin guest.
The test uses the unchanged 17,432-byte `Base.lproj/Spectacle.nib` shipped in
Spectacle 1.2. The executable doesn't supply window coordinates, controls,
titles or selectors to the constructor; its literals are expected results.

```sh
kernel=$(IN=../inauguration/in-cli/target/release/in bash scripts/select-kernel.sh "$out")
ZLIB_DIR="$ZLIB_SOURCE" bash fixtures/darwin-dialog/check-qemu.sh \
    "$SDK" "$SPECTACLE_RELEASE_NIB" "$kernel" "$out" "$SPECTACLE_RELEASE_ASSETS_CAR"
```

Use the macOS 10.12 SDK, Clang/LLD 19 and a source-built Space kernel.
The script verifies the nib digest, builds the SDK client and providers, uses
the ordinary bundle packager, and checks the complete serial transcript.
`$out/dialog-serial.log` records the guest results. A separate reader check
renumbers the object table, changes the order and number of children, and
changes the Quit title and frame. It also rejects nine broken relationships
or values. Removing labels requires removing their ownership and editor
entries too: the detached projection uses the same startup plan as a live
launch. Neither check rewrites the original nib.

The selected connector is `SpectacleAppDelegate.accessiblityAccessDialogWindow`
(the archived spelling). The window template is UID 147; its content view is
UID 152. All five ordered children are represented as Objective-C objects:

| UID | Class | Archived frame (x, y, w, h) | Value or action |
|---:|---|---|---|
| 154 | NSTextField | 129, 321, 522, 17 | Spectacle would like to control your windows using accessibility features. |
| 174 | NSTextField | 129, 295, 522, 17 | Grant access to this application in System Preferences. |
| 182 | NSButton | 213, 251, 212, 32 | Open System Preferences; cell 185 → delegate 9, `openSystemPreferences:` |
| 193 | NSButton | 425, 251, 147, 32 | Quit Spectacle; button → application owner 2, `terminate:` |
| 199 | NSImageView | −27, −383, 835, 653 | `Security & Privacy`, a 780×654, 1× premultiplied BGRA rendition from the selected `Assets.car` |

The window owns its content; the content's array owns the children. The test
retains a child across window release and observes its cleared superview. In
content coordinates `(500,278)` hits Quit; `(500,255)` hits the overlapping
image view; an out-of-bounds point hits nothing. `performClick:` on the Quit
hit dispatches the archived selector to `NSApp` and exits 0, including on
relaunch. These are **programmatic hits**, not pointer events. Trying the
Preferences action exits 127: its explicit archived target is uninstantiated,
not nil or a fabricated delegate.

This is not a general `NSNib` unarchiver. Projection and public constructors
use the same `NSWindow`, `NSButton` and `NSTextField` objects in the guest.
Projection supports one layer of up to 16 enabled controls, integral geometry
and printable ASCII strings.
The reader follows the cells for values and action connections, not arbitrary
font, color, appearance, drag, editing or localization state. It doesn't
install the window on an application delegate or treat a partial archive as
successful application startup. Ordinary `NSApplicationMain` on these bytes
still exits 127 before lifecycle callbacks.

## Presentation and interaction

`darwinrun --modal dialog modal` grants the probe a 780×360 content loan and
focused seat input. `[NSApp runModalForWindow:win]` discovers the loan before
touching its mappings, draws the children in sibling order, and submits full
damage and commit. Geometry flips once from bottom-left Cocoa coordinates to
top-left pixels. Buttons and labels draw their actual strings in 14 px
[Geist Regular](../../assets/fonts/Geist-Regular.ttf) ([OFL](../../assets/fonts/Geist-OFL.txt)). The provider stores
95 printable ASCII glyphs, proportional advances, bearings and two-bit
grayscale coverage in its existing RX pages. It blends into the guest canvas
and clips to each control; it never scales a string to fit. The frame, text,
target and action still come from the objects. This is a single modal UI
strike, not Apple's typography, arbitrary font sizes or shaping. The
compositor positions the native window, not the AppKit provider.

The [SDK modal](sdk-modal.m) sets a single attributed run, assigns it back
to the same field and drains the source pool before presentation. The pixel
check expects `#336699` at full coverage and checks both intermediate shades.
The narrow second field receives the same run and then plain text. Its
clipped glyphs must use the default ink, with no leftover foreground.

Normal builds and tests use checked-in data and do not require a host font
renderer. To regenerate the provider strike and the independent whole-control
test masks, use Pillow 11.3.0 with FreeType 2.13.3 from the repository root:

```sh
python3 scripts/make-appkit-strike.py assets/fonts/Geist-Regular.ttf > services/darwin-appkit-strike.h
python3 fixtures/darwin-dialog/text_reference.py assets/fonts/Geist-Regular.ttf
```

The guest reads the selected unmodified catalog through ordinary file I/O.
The bounded image-cell renderer implements centered, unscaled placement with
frame clipping. The release rendition's top-left lands at content pixel
`(0,90)`. Decode uses 64 KiB of unpublished scanlines outside every image,
never the guest stack. Those lines are repainted before commit. A layout
without enough disjoint top or bottom scanlines, a missing/unsupported image,
or an unavailable decoder refuses presentation. A 64×16 `--surface` loan is
not upgraded to an input grant. Nothing reads keys or clicks from stdin.

The [QEMU check](check-modal.py) compares both labels, both button titles and 195,000
composited image pixels with independent references. Tab moves the focus
border. Pressing Quit changes its appearance; dragging out and releasing
does not activate it. A press and release on Quit dispatches its archived
`terminate:` to `NSApp` and clears the scanout. On a fresh launch, keyboard
activation of Preferences exits 127 because its explicit target is absent.
Projection is not Spectacle startup or execution of its delegate.

[`sdk-modal.m`](sdk-modal.m) exercises the same provider without private APIs,
release resources or libz. This independent macOS SDK guest creates its own
window, two labels and a button. The second label is shorter and narrower
than its string; the check verifies the clipped glyphs and that no ink lands
outside the authored frame. Tab then Space calls its `finishReview:` action,
which checks sender identity and `NSApp.modalWindow` and stops the modal with
code 23. A second launch hides the window instead of stopping the modal.
The driver checks the aborted result, clean exit and cleared scanout.
On the next launch the guest assigns a mutable Return key equivalent,
changes the source string and verifies the copy through both button and cell.
This launch also adds a two-state `NSButtonTypeSwitch`. Tab and Space check
it. The callback hides and restores the window twice idempotently, checking
that the same modal regains a new graphics context. The driver checks that
the switch stays checked without focus. While checked, Finish review is dimmed,
ignores Return and pointer clicks, and is skipped by Tab. Clicking the switch
label unchecks it and restores the button. Return then closes the dialog.
On the fourth launch, Tab
skips the vertical `NSBox` separator and focuses `NSSearchField`. The test
checks both separator frames and the surrounding pixels for a single centered
rule. Typing `a bc` and Backspace updates the visible
text without sending an action. Return submits `a b` to `filter:` even
though Finish review has a Return equivalent. Dragging onto or off the
clear button leaves the text intact. Clicking it sends an empty value and
restores the placeholder. Tab skips the horizontal separator and Space
finishes the review. The guest checks
the sender, both values and the modal result before exiting. Inspect PPMs and
serial logs in `$out/sdk-live` and `$out/catalog-live`. Omit the final catalog
argument for the SDK-only positive presentation and missing-image checks.

The profile supports one synchronous main-thread modal, not a general AppKit
event loop, general text editing, nested windows or configurable image-cell scaling.

## Testing the signed release

Run the scanout, pointer and keyboard checks on the original app using `release`:

```sh
python3 fixtures/darwin-dialog/check-modal.py "$SIGNED_KERNEL_IMAGE" "$out/release" release \
    "$SPECTACLE_APP/Contents/Resources/Assets.car"
```

Prepare the image on macOS so the packager can verify the original app and
its bundled Sparkle framework with `codesign`. Use the kernel built with
upstream Inauguration and the full Darwin provider set from
`scripts/darwin-providers.sh`, including JavaScriptCore, XML, zlib, bzip2,
Security, CommonCrypto and unwind. With those `kind:path` records in the Bash
array `darwin_providers`, select the release's startup files as follows:

```bash
resources="$SPECTACLE_APP/Contents/Resources"
selection=(--framework-info)
for file in Assets.car Defaults.plist dsa_public.pem Base.lproj/SpectaclePreferencesWindow.nib; do
    selection+=(--bundle-resource "$file")
done
for file in "$resources/Window Position Calculations/"*.js; do
    selection+=(--bundle-resource "${file#"$resources/"}")
done
python3 scripts/pack-sci-image.py "$kernel" "$SIGNED_KERNEL_IMAGE" \
    --verify-developer-id "${selection[@]}" "20:$SPECTACLE_APP" "${darwin_providers[@]}"
```

The packager includes the main nib and app Info.plist itself. Keep the release
files outside the repository.
The test pins the executable, nested Sparkle binary and catalog to build 672
and requires the packager's verified-framework flag. It launches `darwinrun
--modal Spectacle`; the probe cannot stand in for the executable. Passing
requires both archived labels, both button titles and the catalog image on
screen. Dragging off Quit and releasing must leave the dialog open. Clicking
Quit must exit the process and clear its surface.

The check then relaunches Spectacle three times in the same VM without moving the
pointer. Each dialog must start with neither button focused. On the first
relaunch, Tab and Return activate Open System Preferences. The check requires
Spectacle's own missing `Security.prefPane` diagnostic before exit 127 and
surface cleanup. A failure retaining the search result also exits 127 but
never reaches that diagnostic. On each remaining launch, two Tab presses
move focus first to Open System Preferences and then to Quit Spectacle. The
check compares both borders after each press, then confirms Quit with Space
on one launch and Return on the other. Each launch must exit with status 0,
return to the shell and clear the surface. This does not open System
Preferences or grant accessibility access.
