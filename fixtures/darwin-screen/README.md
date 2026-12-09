# NSScreen from a granted display description

`client.m` links against the macOS 10.12 SDK, not the provider. It checks both
runtime and linked class identity, fast enumeration, indexed access, NSRect
struct returns, and the floating-point backing scale. The Space provider has
one primary screen. It reads logical points, not framebuffer pixels. Without
metadata authority `mainScreen` is nil and `screens` is a real empty NSArray.
With or without metadata, this client cannot submit a surface or poll a seat.
No window, multi-monitor policy, or display-configuration notifications are implied.

From the repository root, set `sdk`, `out`, `kernel`, and `providers` to the
SDK, scratch directory, built kernel, and provider directory. Use the ACX1
loader and libobjc with this AppKit; the legacy first-page class identities
are unchanged. The kernel must implement the 40-byte output description.

```sh
bash fixtures/darwin-screen/build.sh "$sdk" "$out"
cc -Wall -Wextra -Werror fixtures/darwin-screen/geometry.c -o "$out/geometry" && "$out/geometry"
python3 scripts/pack-sci-image.py "$kernel" "$out/screen.bin" "20:$out/screen.macho" \
  "21:$providers/libsystem.bin" "23:$providers/foundation.bin" "24:$providers/libobjc.bin" \
  "27:$providers/appkit.bin" "29:$providers/corefoundation.bin"
python3 fixtures/darwin-screen/check.py "$out/screen.bin" "$out/screen.log"
```

The boot test covers ungranted launches before and after two granted modes:
1920×1080 at 1× and the same physical mode at 1.5× (1280×720 points). The
host geometry check uses an offset output and unequal top/bottom insets:
the real compositor currently reserves the same height on both edges.

On an interactive Intel Mac or under Rosetta, run `./screen.macho native`
against real AppKit. That mode allows multiple displays and a main screen
other than the first. It checks the primary origin, containment of each
visible frame in its own full frame, positive scale, and membership of the
main screen. It issues no Space syscalls and does not assume monitor sizes.
