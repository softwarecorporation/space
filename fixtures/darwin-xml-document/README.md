# Run the NSXMLDocument client

The x86_64 client opens `Feed #1.xml` as a file URL ending in `Feed%20%231.xml`.
It passes `NSXMLNodeLoadExternalEntitiesNever` (`0x80000`) to the initializer.
`/rss/channel/item` must select two distinct nodes, excluding both `other:item`
and the `item` under `archive`. The cursor must return the nodes in array order
and stay exhausted. Separate queries check that `title` and `link` keep their
names and that absent paths return an empty array rather than nil.

`objc_getClass("NSXMLElement")` must match `[NSXMLElement class]`. The client
checks each item's `class`, accepting a concrete subclass via `isKindOfClass:`.
It reads the attribute nodes by `name` and `stringValue`, in any attribute
order. The first item must have exactly `id="one"` and `meta:id="A&B"` (decoded
from `A&amp;B`), not the `xmlns:meta` declaration. The second must have only
`id="two"`. `attributeForName:` must return the same nodes as `attributes`,
or nil for a missing name. `title` may return nil or an empty attribute array.

The client retains the `title` query result and the first item's attribute
array, not their individual nodes. After releasing the document and draining
the pool on macOS, it reads the title node's name and the prefixed attribute's
name and decoded value again.

## Run on macOS

From the repository root, on Intel macOS or Apple silicon with Rosetta:

```sh
f="$PWD/fixtures/darwin-xml-document"
"$f/xml-document.macho" check "$f/Feed #1.xml"
```

Expect `NSXMLDocument: PASS` and exit 0. The third argument to `main` is an
absolute path; the client does not need an app installed in `/Applications`.
Do not use `dtd` as a macOS comparison. The option forbids loading external
entities, not the internal DTD in `DTD.xml`.

## Package the Space test

Set `KERNEL_BIN` to the kernel and `BUILD_DIR` to the directory containing the
Darwin providers built with XML support. From the repository root:

```sh
f=fixtures/darwin-xml-document
bundle="$BUILD_DIR/Reader.app"
c="$bundle/Contents"
mkdir -p "$c/MacOS" "$c/Resources"
cp "$f/xml-document.macho" "$c/MacOS/Reader"
printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Reader</string></dict></plist>' > "$c/Info.plist"
cp "$f/Feed #1.xml" "$f/Malformed.xml" "$f/DTD.xml" "$c/Resources/"
cp "$f/Feed #1.xml" "$c/Resources/Omitted.xml"
python3 scripts/pack-sci-image.py "$KERNEL_BIN" "$BUILD_DIR/xml-test.bin" \
    "20:$bundle" "21:$BUILD_DIR/libsystem.bin" "23:$BUILD_DIR/foundation-xml.bin" \
    "24:$BUILD_DIR/libobjc.bin" "29:$BUILD_DIR/corefoundation.bin" "43:$BUILD_DIR/xml.bin" \
    --bundle-resource 'Feed #1.xml' --bundle-resource Malformed.xml --bundle-resource DTD.xml
```

Boot `xml-test.bin` and run the following commands. Each must print the indicated
line followed by `darwin: process exit 0`:

| Space command | Expected line |
| --- | --- |
| `darwinrun xml check` | `NSXMLDocument: PASS` |
| `darwinrun xml missing` | `NSXMLDocument missing: PASS` |
| `darwinrun xml malformed` | `NSXMLDocument malformed: PASS` |
| `darwinrun xml dtd` | `NSXMLDocument DTD denied: PASS` |
| `darwinrun xml invalid-xpath` | `NSXMLDocument invalid XPath: PASS` |
| `darwinrun xml nonfile` | `NSXMLDocument nonfile URL denied: PASS` |

`missing` opens `Omitted.xml`, present on the packaging host but absent from
the guest selection. `malformed` and `dtd` require a visible input file, so a
packaging mistake cannot count as parser refusal. All three modes require a
nil document and a non-nil error.

Run `invalid-xpath` and `nonfile` only on Space. The former opens the valid
feed before querying `/rss/channel/item[`. The latter uses `+[NSURL URLWithString:]`
to create `http://example.invalid/feed.xml` and verifies it is not a file URL.
Both operations must return nil with an error that has a domain. `nonfile`
exits 64 before constructing the URL when native `NSURLSession` is present.

## Rebuild the binary

```sh
w=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-xml-document/rebuild.sh "$w/apple-sdks/MacOSX10.12.sdk" "$w/xml-document-rebuilt"
```

The script uses Clang and LLD 19 and compares the result byte for byte with
`xml-document.macho`.
