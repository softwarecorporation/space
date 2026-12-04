# NSView frame round-trip

[view.m](view.m) builds against `<AppKit/NSView.h>` from the macOS 10.12
SDK. It creates a plain `NSView` and an instance of `FrameProbe`, a guest
subclass that overrides only `initWithFrame:` and calls its superclass
implementation. Neither the subclass nor the client stores a frame on the
provider's behalf. No window, event loop or display server is part of the test.

Success writes `AppKit NSView frame: PASS` followed by LF and returns 0.
Each failed check returns before printing the success message:

| Exit | Failed check |
| ---: | --- |
| 1 | Named class lookup and superclass identities: `FrameProbe` → `NSView` → `NSResponder` → `NSObject` → `Nil`. |
| 2 | Both objects are non-nil, distinct and of the expected classes; the override ran once. |
| 3 | `frame` returns all four initializer arguments for each view. |
| 4 | `setFrame:` replaces all four fields on the subclass only. |
| 5 | `setFrameOrigin:` moves the base view, preserving its size and the subclass's frame. |
| 6 | `setFrameSize:` sets the subclass size to `(0, 12.75)`, preserving its origin and the base view's frame. |
| 7 | Writing the success message failed. |

Both views receive `frame` after each mutation. All coordinates are exactly
representable in binary, so field-by-field equality checks need no tolerance.
This tests frame storage and dispatch, not bounds, drawing, or window layout.

## Rebuild and inspect

Use Clang/LLD 19.1.7 and the [AppKit sparse SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-view/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/view-rebuild"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/view-rebuild/view.macho"
```

The script compares the rebuilt x86_64 PIE byte-for-byte with `view.macho`
(18,080 bytes; SHA-256 `f0ddfc6c92ef88a66b425f76c8cb668c955ef67029453a6f92718b81fbc68461`).

The Spectacle release executable binds `_OBJC_METACLASS_$_NSObject` to
libobjc in its subclass metadata. Linking `-lobjc -framework AppKit -lSystem`,
as in [darwin-nib-delegate](../darwin-nib-delegate/rebuild.sh), produces that
same provider binding here: libobjc is ordinal 1, AppKit supplies the NSView
class and metaclass at ordinal 2, and libSystem is ordinal 3. Linking AppKit
first instead produces a CoreFoundation-ordinal NSObject metaclass bind. That
variant is unsupported by Space; no bind records are filtered or rewritten.

The subclass initializer calls `_objc_msgSendSuper2` with the
32-byte `NSRect` argument on the stack; each `frame` read calls
`_objc_msgSend_stret` with caller-provided result storage. The fixture links
against SDK stubs, not a Space provider or a copy of Apple framework code.
