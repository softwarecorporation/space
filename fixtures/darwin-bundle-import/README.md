# A bundled framework with two text pages and a CoreGraphics data import

`RectProbe.app/Contents/MacOS/RectProbe` calls `_rect_checksum` in the bundled
`Frameworks/RectCheck.framework/Versions/A/RectCheck`. That function reads all
four `CGFloat` fields of the SDK-declared `CGRectNull` through the dylib's GOT.
It returns −1 unless the binary64 representations are exactly `(+∞, +∞, +0, +0)`.
Otherwise it returns the unsigned 32-bit FNV-1a checksum of the argument bytes,
excluding the trailing NUL. It reads the FNV offset basis from a four-byte
literal after `__text`; the volatile read prevents clang from substituting an
immediate. Even an empty argument checks the rectangle and reads the literal.

| Arguments | Exact stdout (LF shown as `\n`) | Exit status |
| --- | --- | ---: |
| None (uses `Space`) | `c1c43225\n` | 0 |
| `Guest` | `64184d93\n` | 0 |
| One empty string | `811c9dc5\n` | 0 |
| Two or more arguments | Empty | 1 |

A readable but incorrect rectangle produces no output and exit status 2. A
Linux x86_64 host check called the linked `_rect_checksum` on page two with
the GOT on page three bound to a test rectangle and marked read-only. All
three checksums matched; changing each rectangle field independently returned
−1. This checks computation, not Space's Mach-O loader or guest permissions.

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
xxd -g1 -s 0x3000 -l 24 "$lib"
```

| Linked file | Bytes | SHA-256 |
| --- | ---: | --- |
| `RectProbe` | 12624 | `ba6743f2be40eef73ab4ef0273eb875413a7d9787d974d1c296e08c35a9ecb89` |
| `RectCheck` | 12448 | `e17fc77cf9df2720aa22c94feb0baa80f81bd5692e5368757f69cadb14e8fa3f` |

## Loader contract

The executable has two `LC_LOAD_DYLIB` commands: `@rpath/RectCheck.framework/Versions/A/RectCheck`
(ordinal 1, lazy `_rect_checksum`) and `/usr/lib/libSystem.B.dylib` (ordinal 2,
lazy `_putchar` and nonlazy `dyld_stub_binder`). Its runpath is
`@executable_path/../Frameworks`. It does not import CoreGraphics.

The dylib has just one dependency: `/System/Library/Frameworks/CoreGraphics.framework/Versions/A/CoreGraphics`,
ordinal **1 in the dylib**, compatibility 64.0.0 and current 1070.13.0.
`ld64.lld -headerpad 1000` reserves 0x1000 bytes after the load commands:
the first 4 KiB page contains no function body. The loader must execute from
the second page and bind the GOT on the third page without exposing it as
writable or executable to the guest. Segment file offsets equal the unslid
VM addresses below:

| Segment | Start | VM/file size | Init/max protection | Sections |
| --- | ---: | ---: | --- | --- |
| `__TEXT` | `0x0000` | `0x2000` | RX/RX | `__text` at `0x1380`, `0x69` bytes (`flags=0x80000400`); `__literals` at `0x13f0`, 4 bytes (`flags=0`) |
| `__DATA_CONST` | `0x2000` | `0x1000` | RW/RW, `SG_READ_ONLY` | `__got` at `0x2000`, one 8-byte nonlazy pointer (`flags=6`) |
| `__LINKEDIT` | `0x3000` | `0xa0` | R/R | None |

Clang emits the offset basis in `rect.o` as `__TEXT,__literal4`
(`S_4BYTE_LITERALS`, `flags=3`). LLD places it in `__TEXT,__literals`
(`S_REGULAR`, no instruction attributes). The `movl` at `0x13b5` reads
`c5 9d 1c 81` from `0x13f0` (`0x13bb + 0x35`). Code and literal share
the second RX page; the literal is data, not a function entry.

`LC_DYLD_INFO_ONLY` gives the regular bind stream at file offset `0x3000`,
24 bytes including padding:

```text
40 5f 43 47 52 65 63 74 4e 75 6c 6c 00 51 11 71
00 90 00 00 00 00 00 00
```

`40` names `_CGRectNull` (NUL-terminated, no flags); `51` selects pointer
type; `11` selects library ordinal 1; `71 00` selects segment index 1,
ULEB offset 0. `90` binds once, with default addend 0; `00` ends the stream
and five zero bytes pad it. Rebase, weak and lazy bind sizes are zero. There
are no chained fixups, stubs or unwind sections in the dylib.
The export trie at `0x3018` names only `_rect_checksum` at `0x1380`. Its first
instruction loads the pointer at `0x2000` (`0x1387 + 0xc79`); the subsequent
64-bit compares address offsets 0, 8, 16 and 24 through that pointer.
