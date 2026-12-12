# BSD console utilities for the Darwin loader

`ppt.macho` is a normally linked x86_64 macOS executable built from
[4.4BSD-Lite2 `ppt.c`](https://github.com/sergev/4.4BSD-Lite2/blob/50587b00e922225c62f1706266587f435898126d/usr/src/games/ppt/ppt.c).
It is a cross-build, not an Apple-distributed executable. The included `ppt.c`
is byte-for-byte upstream, including its BSD redistribution conditions and
disclaimer. This product includes software developed by the University of
California, Berkeley and its contributors. Keep `ppt.c` with the binary.

`echo.macho` comes from the same [4.4BSD-Lite2 release](https://github.com/sergev/4.4BSD-Lite2/blob/50587b00e922225c62f1706266587f435898126d/usr/src/bin/echo/echo.c). Keep the unmodified `echo.c` and its license with the executable. The gate runs the SDK-linked utility, not a shell builtin: `echo one %x three` writes the percent sign literally, `echo -n uno dos` omits the newline, and `echo` writes just a newline. Each invocation exits zero. This exercises Darwin `_printf` through Space's unbuffered stdout and the same bounded format conversions as `_fprintf`; it does not imply full libc formatting or locale support.

## Rebuild and check

Use Clang and LLD 19.1.7 (Debian `19.1.7-3+b1`) and the macOS 10.12 SDK.
The SDK is a **build input only**, not part of this fixture. From the repo root:

```bash
work=.amp/in/orb-backup/apple-cli
mkdir -p "$work"
git clone --filter=blob:none --no-checkout https://github.com/phracker/MacOSX-SDKs.git "$work/apple-sdks"
git -C "$work/apple-sdks" sparse-checkout set MacOSX10.12.sdk/usr/include MacOSX10.12.sdk/usr/lib
git -C "$work/apple-sdks" checkout --detach 041600eda65c6a668f66cb7d56b7d1da3e8bcc93
bash fixtures/darwin-cli/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/rebuilt"
```

The script builds and exercises the host executable, cross-compiles the same
source, links against the SDK's unmodified `libSystem.tbd` and checks the
Mach-O byte-for-byte against this fixture. No SDK dylib, replacement functions,
custom entry point or Space import declarations are linked into the image.

| SHA-256 | File |
| --- | --- |
| `070fdafd5d8934a7c1c8cffd58b25d7f8f9d2e3ece89308ca749b47726c6ba36` | `ppt.c` |
| `dd6e708c139c520c589469f9e62ce559932e41e59258b43d93b37f83bedf1a71` | `ppt.macho` (12,720 bytes) |

## Loader-facing contract

`LC_MAIN.entryoff = 0x5d0`, relative to `__TEXT` at `0x100000000`. The image
is PIE; the addresses below are before slide. `LC_LOAD_DYLINKER` names
`/usr/lib/dyld`; the sole `LC_LOAD_DYLIB` names `/usr/lib/libSystem.B.dylib`
(ordinal 1, compatibility 1.0.0, current 1238.0.0). `LC_DYLD_INFO_ONLY`
contains a classic rebase stream, an ordinary bind stream and a lazy bind
stream. There are no weak binds or chained fixups.

| Stream | Section | Pointer address | Symbol |
| --- | --- | --- | --- |
| Bind | `__DATA,__got` | `0x100002000` | `dyld_stub_binder` |
| Lazy | `__DATA,__la_symbol_ptr` | `0x100002008` | `_getchar` |
| Lazy | `__DATA,__la_symbol_ptr` | `0x100002010` | `_exit` |
| Lazy | `__DATA,__la_symbol_ptr` | `0x100002018` | `_puts` |
| Lazy | `__DATA,__la_symbol_ptr` | `0x100002020` | `_putchar` |

All four lazy slots also have pointer rebases. Mach-O `_exit` here denotes C
`exit(int)`, not C `_exit(int)`. The guest calls `exit(0)` rather than returning
from `main`. `getchar()` must distinguish byte `0xff` from EOF (−1).

```bash
llvm-objdump-19 --macho -p --dylibs-used --rebase --bind --weak-bind --lazy-bind fixtures/darwin-cli/ppt.macho
```

## Observable result

`ppt A B` punches two rows, one per character with no implied space between
arguments. Exit status is zero; stderr is empty. The last line ends in LF.

```text
___________
| o   .  o|
| o   . o |
___________
```

With no arguments `ppt` reads stdin through EOF instead. `check-output.py`
checks exact bytes for both input paths, including an empty operand and binary
stdin. Its four cases passed against the native Linux build; that is the oracle,
not evidence that Space or macOS has run the Mach-O. On an x86_64 Mac, the same
check is `python3 fixtures/darwin-cli/check-output.py fixtures/darwin-cli/ppt.macho`.
