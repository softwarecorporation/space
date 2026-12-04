# Bundle-relative Arithmetic dylib

`ArithmeticProbe.app/Contents/MacOS/ArithmeticProbe` calls `arithmetic_mix` in
a separate, dependency-free Mach-O dylib for every input byte. Starting with
`0x811c9dc5`, the function XORs the state with the input byte, multiplies by
`0x01000193` modulo 2³², then rotates left seven bits. Only the dylib implements
the calculation. The client prints the final state as eight lowercase hex
digits and LF. All of these invocations should exit 0:

| Argument | Input | Stdout (before LF) |
| --- | --- | --- |
| none | `Space` | `bac858f5` |
| `Guest` | `Guest` | `509cc37a` |
| `''` | empty | `811c9dc5` |

The empty input is a control: it returns the seed without calling the export.

## Rebuild and inspect

Use Clang and LLD 19.1.7 and the [macOS 10.12 SDK checkout](../darwin-cli/README.md#rebuild-and-check)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repo root:

```sh
dir=fixtures/darwin-bundle-dylib
out=.amp/in/orb-backup/arithmetic-probe/rebuilt
bash "$dir/rebuild.sh" .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk "$out"
app=$out/ArithmeticProbe.app/Contents
lib=$app/Frameworks/Arithmetic.framework/Versions/A/Arithmetic
exe=$app/MacOS/ArithmeticProbe
llvm-otool-19 -l "$lib" "$exe"
llvm-objdump-19 --macho --disassemble --exports-trie "$lib"
llvm-objdump-19 --macho --bind --lazy-bind --indirect-symbols "$exe"
xxd -g1 -s 4096 -l 24 "$lib"
```

`rebuild.sh` byte-compares both linked files with the checked-in copies.
No Mach-O data is generated or changed after linking.

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| `ArithmeticProbe` | 12624 | `105643c5f91ea27eb5fc1fe8648571c059aeea0f4ecc89b7d8d5ef4ec777c7bb` |
| `Arithmetic` | 4168 | `f2d819cacaa2912052653997fbeea8cc6f60ac970acd62a114f1676f33159ef0` |

The x86_64 `MH_EXECUTE` has `_main` at `0x100000600` (`LC_MAIN.entryoff = 0x600`).
`LC_RPATH` is `@executable_path/../Frameworks`. The first `LC_LOAD_DYLIB` is
`@rpath/Arithmetic.framework/Versions/A/Arithmetic`, matching the dylib's
`LC_ID_DYLIB`; the second is `/usr/lib/libSystem.B.dylib`. The import stub at
`0x10000074a` uses the lazy pointer at `0x100002010` for `_arithmetic_mix`
(ordinal 1). `_putchar` and `dyld_stub_binder` are from libSystem (ordinal 2).

The x86_64 `MH_DYLIB` has only two segments: `__TEXT` at VM/file offset 0
(4096 bytes, RX), and `__LINKEDIT` at `0x1000` (72 bytes, R). Neither permits
writes. Its only code section is 17 bytes at `0x250`. There are no dependent
libraries, undefined symbols, relocations or chained fixups; the rebase, bind,
weak bind and lazy bind sizes in `LC_DYLD_INFO_ONLY` are all zero.

The 24-byte export trie at file offset `0x1000` is:

```text
00 01 5f 61 72 69 74 68 6d 65 74 69 63 5f 6d 69
78 00 13 03 00 d0 04 00
```

Root: no terminal, one edge named `_arithmetic_mix` to trie offset `0x13`.
Leaf: three terminal bytes, flags zero, address ULEB `d0 04` = `0x250`, then
zero children. This is an image-relative export, not an absolute load address.
