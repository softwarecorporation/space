# A bundled framework with a CoreGraphics data import

`RectProbe.app/Contents/MacOS/RectProbe` calls `_rect_checksum` in the bundled
`Frameworks/RectCheck.framework/Versions/A/RectCheck`. That function reads all
four `CGFloat` fields of the SDK-declared `CGRectNull` through the dylib's GOT.
It returns −1 unless the binary64 representations are exactly `(+∞, +∞, +0, +0)`.
Otherwise it returns the unsigned 32-bit FNV-1a checksum of the argument bytes,
excluding the trailing NUL. Even an empty argument checks the rectangle.

| Arguments | Exact stdout (LF shown as `\n`) | Exit status |
| --- | --- | ---: |
| None (uses `Space`) | `c1c43225\n` | 0 |
| `Guest` | `64184d93\n` | 0 |
| One empty string | `811c9dc5\n` | 0 |
| Two or more arguments | Empty | 1 |

A readable but incorrect rectangle produces no output and exit status 2. A
host check ran the linked x86_64 dylib instructions with a supplied GOT slot
and a Linux build of `main.c`: all three checksum cases matched, and changing
each rectangle field independently produced status 2. This checks computation,
not Mach-O loading, dyld binding or Space execution.

## Rebuild

Use Debian clang-19 and ld64.lld-19 (19.1.7) and the [SDK checkout](../darwin-cli/README.md#rebuild-and-check)
at `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`, including `MacOSX10.12.sdk/System/Library/Frameworks`.
From the repo root, rebuild both files and compare them byte-for-byte:

```bash
dir=fixtures/darwin-bundle-import
bash "$dir/rebuild.sh" .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk .amp/in/orb-backup/rect-probe/rebuilt
app=$dir/RectProbe.app/Contents
lib=$app/Frameworks/RectCheck.framework/Versions/A/RectCheck
llvm-otool-19 -l "$lib"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind --exports-trie --disassemble "$lib"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$app/MacOS/RectProbe"
xxd -g1 -s 8192 -l 24 "$lib"
```

| Linked file | Bytes | SHA-256 |
| --- | ---: | --- |
| `RectProbe` | 12624 | `ba6743f2be40eef73ab4ef0273eb875413a7d9787d974d1c296e08c35a9ecb89` |
| `RectCheck` | 8320 | `adb97591d26a2be58fd92b9ab0edbe7e8fe16c4ef628d36b940245a1471b899f` |

## Loader contract

The executable has two `LC_LOAD_DYLIB` commands: `@rpath/RectCheck.framework/Versions/A/RectCheck`
(ordinal 1, lazy `_rect_checksum`) and `/usr/lib/libSystem.B.dylib` (ordinal 2,
lazy `_putchar` and nonlazy `dyld_stub_binder`). Its runpath is
`@executable_path/../Frameworks`. It does not import CoreGraphics.

The dylib has just one dependency: `/System/Library/Frameworks/CoreGraphics.framework/Versions/A/CoreGraphics`,
ordinal **1 in the dylib**, compatibility 64.0.0 and current 1070.13.0.
Its segment file offsets equal the following unslid VM addresses:

| Segment | Start | VM/file size | Init/max protection | Sections |
| --- | ---: | ---: | --- | --- |
| `__TEXT` | `0x0000` | `0x1000` | RX/RX | `__text` at `0x350`, `0x6f` bytes |
| `__DATA_CONST` | `0x1000` | `0x1000` | RW/RW, `SG_READ_ONLY` | `__got` at `0x1000`, one 8-byte nonlazy pointer (`flags=6`) |
| `__LINKEDIT` | `0x2000` | `0x80` | R/R | None |

`LC_DYLD_INFO_ONLY` gives the regular bind stream at file offset `0x2000`,
24 bytes including padding:

```text
40 5f 43 47 52 65 63 74 4e 75 6c 6c 00 51 11 71
00 90 00 00 00 00 00 00
```

`40` names `_CGRectNull` (NUL-terminated, no flags); `51` selects pointer
type; `11` selects library ordinal 1; `71 00` selects segment index 1,
ULEB offset 0. `90` binds once, with default addend 0; `00` ends the stream
and five zero bytes pad it. Rebase, weak and lazy bind sizes are zero. There
are no chained fixups, stubs, text constants or unwind sections in the dylib.
The export trie at `0x2018` names only `_rect_checksum` at `0x350`. Its first
instruction loads the pointer at `0x1000` relative to RIP; the subsequent
64-bit compares address offsets 0, 8, 16 and 24 through that pointer.
