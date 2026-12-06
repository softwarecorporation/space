# NSFont point sizes

Run `./fixtures/darwin-font/font.macho` on Intel macOS or Apple silicon with
Rosetta. The portable invocation should print `NSFont: PASS` and exit 0.

The client asks AppKit for monospaced-digit system fonts at regular weight,
retains all five results, then reads their point sizes and releases them in
reverse order. The requested sizes are 9, 17.25, 0, −1, and 28.5 points.
For 0 and −1 the expected value is the running system's `+[NSFont systemFontSize]`,
not a hard-coded number. This invocation neither compares font pointers nor
assumes anything about the font's glyph IDs or metrics.

Exit 1 means the reported system size was not finite and positive. Exits 2–6
mean a retained result was nil, and exits 7–11 mean its point size was wrong
(in the request order above). Exit 12 means writing the success line failed.

## Space-only metrics

The font case in `scripts/check-foreign-syscalls.sh` runs `darwinrun font`,
`darwinrun font metrics`, then `darwinrun font` again. The middle invocation
expects `SpaceSans metrics: PASS` and exit 0. Its reference is the bundled
[SpaceSans.ttf](../../assets/fonts/SpaceSans.ttf), **not** the macOS system font.
The face has 96 glyphs and 1000 units per em. Tabular digits use the widest
digit (680 units), while `I` and `H` retain their distinct widths.

| Glyph IDs | 25 pt advance (width, height) | 12.5 pt advance (width, height) |
| --- | --- | --- |
| 17–26 (`0`–`9`) | (17, 0) | (8.5, 0) |
| 42 (`I`) | (9, 0) | (4.5, 0) |
| 41 (`H`) | (16.5, 0) | (8.25, 0) |

For 25 pt, exits 20–23 identify a wrong glyph count, digit advance, `I`
advance, or `H` advance, respectively. For 12.5 pt the same checks return
30–33. These are metric queries through `-advancementForGlyph:`, not a
rendering test. Unknown arguments return 64.

## Rebuild

From the repository root with Clang and LLD 19.1.7 and the [pinned macOS
10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-font/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/font-rebuilt"
llvm-nm-19 -um "$work/font-rebuilt/font.macho"
```

The script compares the rebuilt executable byte-for-byte with `font.macho`
(SHA-256 `7bcd0aa8e6f29c341cd002bb275bd412cad41083f88d0ebf92eec92e08c611e1`).
It imports `NSFont` and `NSFontWeightRegular` from AppKit, `objc_msgSend` from
libobjc, and `puts`, `strcmp` and `dyld_stub_binder` from libSystem.
