# CoreGraphics rectangles and global Blocks

`geometry.macho` is a normally linked x86_64 macOS 10.12 console executable.
It exercises all eleven CoreGraphics imports found in [Spectacle
1.2](https://github.com/eczarny/spectacle/releases/tag/1.2). It also copies,
calls and releases a compiler-emitted global Block taking two CGRect arguments.
The same client calls `CGWindowLevelForKey` for all 21 published keys, comparing
each signed 32-bit result with the value observed on macOS 27.2. Querying a
window level does not order a window or render pixels.

[Apple's CGGeometry contract](https://developer.apple.com/documentation/coregraphics/cggeometry)
implicitly standardizes rectangles before measuring them. For each axis the
endpoints are the origin and the origin plus the signed extent. Min and max
are the lower and higher endpoints, not always the origin and far corner;
the midpoint is the origin plus half the signed extent. The first four cases
describe the same rectangle in all four orientations and must give identical
results. The last three check zero width, zero height, and a single point at
a nonzero origin. Additional cases check containment, equality, intersection
and `CGRectNull`. Touching edges intersect in a zero-width rectangle; disjoint
rectangles intersect in `CGRectNull`. A finite rectangle contains the null
rectangle, not vice versa. Equality compares standardized sizes, not just
endpoints: at x = 2⁵⁴, widths 0.25 and 0.5 produce the same rounded far edge.

## Build from the repository root

Use NASM, Clang and LLD 19.1.7 (Debian `19.1.7-3+b1` for LLVM), and the
macOS 10.12 SDK. If you have the [sparse SDK checkout for ppt](../darwin-cli/README.md#rebuild-and-check),
add the framework headers and link stubs at that same pinned revision:

```bash
work=.amp/in/orb-backup/apple-cli
git -C "$work/apple-sdks" sparse-checkout add \
  MacOSX10.12.sdk/System/Library/Frameworks/{CoreGraphics,CoreFoundation}.framework
bash fixtures/darwin-geometry/rebuild.sh \
  "$work/apple-sdks/MacOSX10.12.sdk" "$work/geometry"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/geometry/geometry.macho"
```

The script compares the rebuilt client byte-for-byte with `geometry.macho`
(SHA-256 `3ba7a578b1760a70cb0767a2be87d84f4b4af47bca8596277c12ce9c003b6abe`).
It also assembles `coregraphics.bin` from Space's [own implementation](../../services/darwin-coregraphics.asm).
This 4096-byte `SPDYLIB1` page has entry offset zero and twelve page-relative
exports. Map it read/execute, never writable. The caller passes each 32-byte
`CGRect` on the stack by value; the intersection uses a hidden result pointer.
No Apple code or frameworks are shipped.

## Run and expected result

On an x86_64 Mac run `./fixtures/darwin-geometry/geometry.macho`. For the
Space integration, package `geometry.macho` as the selected executable and
provide both user library pages. The image names `/usr/lib/dyld` and has
these `LC_LOAD_DYLIB` commands in order:

| Ordinal | Dependency | Imports | Space provider |
| --- | --- | --- | --- |
| 1 | `/System/Library/Frameworks/CoreGraphics.framework/Versions/A/CoreGraphics` | `_CGWindowLevelForKey`, six `_CGRectGet…` accessors, `_CGRectContainsRect`, `_CGRectEqualToRect`, `_CGRectIsNull`, `_CGRectIntersection`, and the `_CGRectNull` data export | `coregraphics.bin` |
| 2 | `/usr/lib/libSystem.B.dylib` | `_puts`, `dyld_stub_binder`, `__NSConcreteGlobalBlock`, `__Block_copy`, `__Block_release` | `libsystem.bin` (also owns startup) |

Run `darwinrun geometry` in the Space shell. No arguments or stdin are needed.
Expected stdout is `CGRect geometry: PASS` followed by LF, with empty stderr
and exit status 0. Failures return 1–7 for the six accessors, 8–11 for the
rectangle comparisons and intersection, 12–13 for Block lifetime/dispatch,
or 15 + the key for a window-level mismatch. `darwinrun geometry -1` and
`darwinrun geometry 21` probe the two adjacent unpublished keys. Space must
terminate each guest with status 127; returning any level makes the client
exit 14 instead. This refusal is Space policy, not a claim about macOS.
