# NSImage from a selected icon file

`image.macho` opens two different classic 16×16 icons using
`[[NSImage alloc] initWithContentsOfFile:path]`. Each `is32` element has
three RLE color planes; `s8mk` supplies the separate unassociated alpha.
The colors vary with position and image, including at transparent pixels.
The generator also writes an invalid icon whose outer size is correct but
whose first element extends past EOF. It does not create `Missing.icns`.

With `ZLIB_DIR` set, the foreign syscall gate also runs this executable with
`resources.py DEST --png`. Each `ic11` stores the same pixels at 2× scale
using all five PNG filters and two consecutive IDAT chunks. The broken
icon has one incorrect CRC bit. Without the guest libz provider the first
image must fail to load. With libz the client checks both images twice.

On Space the client reads `-[NSData bytes]` and `-length`, follows the TIFF
directory and strips in either byte order, and compares every pixel to its
expected R, G, B and A values. It checks the uncompressed, top-left, chunky
8-bit RGB format with unassociated alpha (`ExtraSamples=2`), not a particular
file hash, tag order, strip offset, or number of rows per strip. Both images
are owned alloc/init results. The client keeps them and their TIFF results
live in the same invocation, rereads the first result after obtaining the
second, asks the first image for its TIFF again, and rereads the second.
No object identity, new retain/release selector, or rendering API is needed.

## Package and run on Space

From the repository root, stage a `Reader.app` with executable name `Reader`:

```sh
fixture=fixtures/darwin-image
bundle="$BUILD_DIR/Reader.app"
mkdir -p "$bundle/Contents/MacOS"
cp "$fixture/image.macho" "$bundle/Contents/MacOS/Reader"
printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Reader</string></dict></plist>' > "$bundle/Contents/Info.plist"
python3 "$fixture/resources.py" "$bundle/Contents/Resources"
```

With the `run_linked` helper and freshly built providers from
`scripts/check-foreign-syscalls.sh`:

```sh
run_linked image "$bundle" 'darwinrun image\ndarwinrun image\n' \
  "$libsystem" "23:$BUILD_DIR/foundation.bin" "24:$BUILD_DIR/libobjc.bin" \
  "27:$BUILD_DIR/appkit.bin" "29:$BUILD_DIR/corefoundation.bin" \
  --bundle-resource First.icns --bundle-resource Second.icns --bundle-resource Broken.icns
```

Each `darwinrun image` should print `NSImage: PASS`, exit 0, and return to the
shell. Do not select `Missing.icns`. For a negative control, replace the
staged `Broken.icns` with a copy of `Second.icns` and repackage with the same
three resources: the client must exit 5 instead of passing. Run `resources.py`
again to restore the malformed input.

| Exit | Failed check |
| ---: | --- |
| 1, 3 | First or second image absent or not 16×16 points |
| 2, 6 | First or second TIFF absent, malformed, or wrong pixels |
| 4, 5 | Missing or broken icon unexpectedly initialized |
| 7, 8, 9 | Earlier TIFF changed, first image changed, or second TIFF changed |
| 10, 64 | Output error or invalid arguments |

## Run on macOS or rebuild

On Intel macOS or Apple silicon with Rosetta, use a new staging directory:

```sh
fixture="$PWD/fixtures/darwin-image"
resources=$(mktemp -d)
python3 "$fixture/resources.py" "$resources"
(cd "$resources" && "$fixture/image.macho" native)
```

The `native` invocation uses relative paths. It checks the sizes, failures,
and TIFF headers, not Space's pixel encoding; AppKit may choose a different
compression or alpha representation. No app bundle installation is required.

To reproduce the executable byte-for-byte using Clang and LLD 19:

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-image/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/image-rebuilt"
llvm-nm-19 -um "$work/image-rebuilt/image.macho"
```
