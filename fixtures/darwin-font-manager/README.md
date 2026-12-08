# Font manager identity in the startup nib

The pinned Spectacle archive contains one `NSCustomObject` whose `NSClassName`
is `NSFontManager`. Its parent is File’s Owner (`NSApplication`); neither end
of any of the 51 connections names it. The object has no archived selection.
The `NSFont` records referenced by cells are separate decoding work.

The [SDK factory contract](https://developer.apple.com/documentation/appkit/nsfontmanager/setfontmanagerfactory(_:))
specifies a factory class set before the main nib loads, and `init` as its
designated initializer. When materializing this framework object, associate
its archive UID with `[NSFontManager sharedFontManager]`, not a fresh `new` or
a hard-coded UID. The default is a real `NSFontManager` instance. A configured
factory can return a different concrete class: check its identity when binding
the actual instance, rather than assuming the archive class is its exact class.
Do not send `sharedFontManager` during metadata-only preflight: the initializer
can run arbitrary client code. The shared object has a +0 return; its activation
owns the reference from `alloc`/`init`.

On the guest main context, the manager records a selected, realized provider
`NSFont` and the multiple-selection flag. Size conversion uses the existing
SpaceSans regular tabular font factory without changing the selection. This is
not support for a Font panel, font discovery, alternative faces, shaping,
rasterization, or direct `alloc`/`init` as an alternative singleton API.

```sh
mkdir -p "$out/providers"
source scripts/darwin-providers.sh
build_darwin_providers "$out/providers"
bash fixtures/darwin-font-manager/check.sh "$SDK" "$SPECTACLE_NIB" \
  "$KERNEL_BIN" "$out/providers" "$out/run"
```

The check compiles two ordinary SDK Mach-Os with differently named subclasses
and a subclass ivar. QEMU checks one initialization, identity across repeated
base/subclass sends, selection replacement, and the measured advance of glyph
42 before and after resizing from 25 to 12.5 points. Separate activations check
an unrelated factory, late reconfiguration, an unrealized font, and recursive
initialization. Each positive run also reads the original nib from packaged
Resources, builds its complete 54-object plan, and maps the binder's refusal
UID back to a class independently absent from that guest's registry. The SDK
executable does not load Spectacle's or Sparkle's classes. A missing application
class in that executable is not a diagnosed launch blocker in the release
process. No nib objects are instantiated by this preflight.
