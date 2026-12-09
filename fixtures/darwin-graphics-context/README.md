# NSGraphicsContext on the Space modal loan

This x86-64 client is compiled against the macOS 10.12 AppKit headers. It
uses public selectors, not Spectacle code, loan addresses or private syscalls.
The SDK distinguishes two stacks: instance saves belong to that context;
class saves also remember which context was current on the calling thread.
Sending an instance save or restore to a nil current context does not draw.

Space implements this on the main context only. A loan is not itself the
current context. A detached `NSWindow` has no drawing destination. Once
`runModalForWindow:` binds the authorized 780×360 loan, that window's
`graphicsContext` can be selected, cleared, saved and restored. Its fill state
starts black. The provider selects the context during its control paint pass
and restores the previous selection before dispatching seat actions. A title
subclass observes that transition while its bytes are read by the painter.
The implemented paint operation is an opaque device-RGB fill of
an integral, positive-sized rectangle, clipped to the content bounds. Flush
submits damage and commit through the existing loan protocol. Closing the
modal clears selection and invalidates outstanding references to that loan.
The class stack and instance stack each have eight levels. Invalid selections,
stack overflow/underflow and stale writes refuse with Space status 127.

This profile does not implement a Core Graphics port, arbitrary bitmap or
window contexts, a general `drawRect:` callback, or gradient/path rasterization.
The detached-window and refusal tests describe Space, not macOS window policy.
The same executable's no-argument test passes on macOS 27.2. A separate native
bitmap probe clears the selection before an instance restore, then restores a
class save. The instance restore leaves the selection empty; the class restore
reselects the saved context. The two painted pixels read back as opaque blue
and red, respectively.

From the repository root, with a source-built kernel and Clang/LLD 19:

```sh
f=fixtures/darwin-graphics-context
bash "$f/rebuild.sh" "$SDK" "$out/rebuild"
mkdir -p "$out/providers"
source scripts/darwin-providers.sh
build_darwin_providers "$out/providers"
p=$out/providers
python3 scripts/pack-sci-image.py "$kernel" "$out/context.bin" "20:$f/client.macho" \
    "21:$p/libsystem.bin" "23:$p/foundation.bin" "24:$p/libobjc.bin" \
    "27:$p/appkit.bin" "29:$p/corefoundation.bin"
python3 "$f/check-qemu.py" "$out/context.bin" "$out/live"
```

The gate sends Tab and Space through the modal seat, compares the blue and
restored red rectangles in QEMU scanout, and checks that the scanout clears
on close. A serial acknowledgment lets the gate capture the committed frame;
it is not the button action. No-grant and small-surface launches cannot draw.
