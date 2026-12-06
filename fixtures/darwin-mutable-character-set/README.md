# Mutable character sets and trimming

`mutable-character-set.macho check` runs the five public Objective-C messages used by Sparkle's `SUPlainInstaller` version filter: start with `+[NSMutableCharacterSet alphanumericCharacterSet]`, create an `NSCharacterSet` from `@".-()"`, union it into the mutable set, take its inverse, and trim an `NSString` with that inverse. Trimming `! (1.2/#beta-7) ?` must produce `(1.2/#beta-7)`; the slash and hash inside the version stay in place.

The client then checks a fresh alphanumeric set and adds a different literal (`#/☃🚀`) to the first. The second must not acquire any of the first set's additions, and the earlier inverse must still trim characters that the new inverse keeps. Membership probes cover a Greek letter, a Deseret letter, snowman, rocket, and a nonmember sharing the rocket's high surrogate. The client compares UTF-16 units, checks empty, all-trim and unchanged results, and also trims directly with the non-inverted literal set. It neither depends on string object identity nor assumes a returned `nil` equals an empty string.

The native probe distinguishes scalar membership from `NSString` trimming at UTF-16 boundaries. The literal set contains U+1F680 but neither surrogate (D83D, DE80), so trimming `🚀A🚀` with it preserves the whole string. U+10400 is an alphanumeric letter, but its two surrogate units are not alphanumeric. Trimming `𐐀A𐐀` with the inverse of a fresh alphanumeric set therefore leaves only `A`.

## Run the native comparator

Run the checked-in x86_64 executable on an Intel Mac or with Rosetta:

```sh
client=fixtures/darwin-mutable-character-set/mutable-character-set.macho
"$client" check
"$client" unsupported
```

`check` prints `NSMutableCharacterSet: PASS` and exits 0 on success. Exit codes 1–2 identify setup or the version case; 3–6 identify membership, independence or snapshot failures; 7–9 identify trimming failures. Exit 11 identifies the rocket boundary case; exit 12 identifies the Deseret boundary case. Invalid arguments exit 64.

`unsupported` prints `NSMutableCharacterSet: sending bitmapRepresentation` before the send. On macOS the selector is supported: a non-nil result prints `NSMutableCharacterSet: bitmapRepresentation returned` and exits 0. On Space the expected refusal is exit 127 **without** the return line.

## Rebuild

Use Clang/LLD 19.1.7 and the [pinned macOS 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect). From the repository root:

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/mutable-charset/fixture/rebuilt
bash fixtures/darwin-mutable-character-set/rebuild.sh "$sdk" "$out"
llvm-nm-19 -um "$out/mutable-character-set.macho"
```

The script compares the rebuild byte-for-byte with the fixture. Both character-set classes bind to Foundation; literal class references bind to CoreFoundation. Clang emits 32-byte `__cfstring` records: an `isa` pointer, flags and padding, a data pointer, and a unit count. The fixture uses the bridge's ASCII (`0x7c8`) and UTF-16LE (`0x7d0`) forms, including real surrogate pairs. No SDK or Foundation implementation is bundled.

Fixture SHA-256: `f084669bff8ad52137acaca70fb83c0536b9850762c3186d09de218f212dbe64`.
