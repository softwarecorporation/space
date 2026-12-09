# Spectacle's status item before the accessibility dialog

In Spectacle 1.2, `-[SpectacleAppDelegate applicationDidFinishLaunching:]`
(lines 32–120) installs six notification-center and two workspace observers,
registers the bundled defaults, collects 18 shortcut menu outlets, and creates
the blacklist/disabled sets, migrating shortcut storage, shortcut manager,
window-position manager and preferences controller. It manages shortcuts and
checks the frontmost app before consulting `AutomaticUpdateCheckEnabled` and
`StatusItemEnabled`. The shipped Defaults.plist enables the status item. The
delegate then configures Sparkle and refreshes shortcut menu items **before**
calling `AXIsProcessTrustedWithOptions(NULL)` and opening a modal if denied.

`enableStatusItem` (308–317) creates a variable-length item, fetches the main
bundle's `Spectacle Status Item` image, marks it as a template, and sets the
item's highlight mode, image, nib menu and version tooltip. `disableStatusItem`
(319–322) removes it in response to a separate notification. Those are source
paths, not a claim that the unmodified signed executable reached its delegate.

Space's AppKit registers the real ObjC classes, creates distinct status items,
retains the configured menu and image, and copies the tooltip. Removal detaches
only the supplied item. The bar is local to the activation. Space has no
status-item presenter; `isVisible` is false. Asking to show the item or pop up
its menu fails with the provider's unsupported-operation exit (127). A work
area, client window, or modal loan is not a desktop status slot. There is no
new syscall, framebuffer mapping, input grant, or global event registration.

The optional catalog build reads only a selected main-bundle Assets.car. Its
private CoreFoundation `CARCODE1` table supplies stateless catalog decoding to
AppKit; the caller still owns the fd, scratch, pixels and presentation. The
streaming modal decoder uses the existing loan; the small-image decoder needs
no loan. It decodes a complete 1× gzip member (bounded to 4 KiB compressed,
3 KiB of output) and checks the trailer before constructing an NSImage. A
missing entry, catalog, codec, or oversized image returns nil. There is no
lookup of arbitrary bundles, 2× selection, or emulation of a status button.

**QEMU:** run `bash fixtures/darwin-status-item/check-qemu.sh "$SDK" "$CAR" "$KERNEL" "$PROVIDERS" "$OUT"`.
Use the 10.12 SDK, the release Assets.car, and the catalog build of both AppKit
and CoreFoundation. The client links against Apple headers and frameworks. It
checks the 20×20 image and all 1,600 TIFF pixel bytes (RGBA FNV-1a `f2102034`),
property ownership across a pool drain, a second item, and removal. It checks
surface submission and seat query/poll denial with and without display-info.
For the tooltip the fixture supplies the version string `1.2`; it does not
implement `SpectacleUtilities.applicationVersion` or Foundation's infoDictionary.
It reruns with the same bytes but no zlib, then with zlib but no selected
catalog. No release binary, icon, or AppKit SDK is distributed here.

**macOS comparison:** in a GUI login session, run
`arch -x86_64 "$OUT/StatusProbe.app/Contents/MacOS/StatusProbe" native`
after `build.sh`. This checks the AppKit property sequence and image size,
but does not assume Space's headless visibility, TIFF layout, or syscall ABI.
