# Darwin read-only stdio probe

`stdio.macho` expects one absolute guest path. Package these seven bytes as
`Reader.app/Contents/Resources/Data` and select `--bundle-resource Data`:

```bash
printf '\000\245\101\377\012\176\200' > "$bundle/Contents/Resources/Data"
```

The file is `00 a5 41 ff 0a 7e 80` in hex, with no trailing newline. With
the probe as the bundle executable, the expected Space exchange is:

```text
space> darwinrun stdio /Applications/Reader.app/Contents/Resources/Data
stdio ok
darwin: process exit 0
```

The probe opens the path in `rb` mode and reads one two-byte item. Five bytes
remain. Asking for three more two-byte items must return **two items**, set
EOF and leave the error indicator clear. The probe compares the complete
items, not the indeterminate value of the partial item. A subsequent read
must still return zero with EOF set and no error.

After `fclose` and `fopen`, both indicators must be clear. A byte-sized read
must return all seven bytes in order, without setting EOF until the next
read. An absent file exits 2; changing only the final byte exits 11. Neither
prints a success line.

The probe keeps this stream at EOF and opens the same file again. It checks
both the reported position (`ftell`) and what the next read actually does:

| Operation | Expected result |
| --- | --- |
| `fseek` with origin 99 at EOF | −1 and `EINVAL`; position stays 7, EOF stays set, no stream error. |
| `fseek` to −2 from end | Position 5, EOF cleared; next byte is `7e`. |
| `fseeko` to 2³² + 1 from start | Full 64-bit position, EOF clear until a read. The read sets EOF without moving; the other stream still reads `00` from position 0. |
| `fseeko` relative to that position, targeting −1 | −1 and `EINVAL`; position and EOF unchanged, no stream error. |
| `fseeko` relative to that position, targeting 3 | EOF cleared; next byte is `ff`. |
| `fseek` by `LONG_MAX` from position 1 on the other stream | −1 with Darwin `EOVERFLOW`; no stream error, next byte still `a5`, first stream still at 4. |
| Read past the end, attempt a write on the read-only stream, then `rewind` | Both EOF and error clear, position returns to zero, the first byte reads as `00` and the other stream stays at 2. |

All closes must succeed before the probe prints `stdio ok` and LF. These
checks exercise unbuffered read-only streams on Space. A native Linux build of `stdio.c` checks overflow
refusal and state preservation but does not require Darwin's overflow errno.

## Reproduce the executable

Use Debian Clang and LLD 19.1.7 and the [macOS 10.12 SDK checkout](../darwin-cli/README.md#rebuild-and-check)
at `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. No SDK files are included.

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-stdio/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/stdio-rebuild"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/stdio-rebuild/stdio.macho"
```

The script checks byte identity against the included 13,096-byte x86_64 PIE
(SHA-256 `7df7ef33f200ab0395aad9a51dd975c9f98e09f5ff12e11f6b9fbbfec604a78a`).
The only dylib is `/usr/lib/libSystem.B.dylib`: lazy imports `_fopen`,
`_fread`, `_ferror`, `_feof`, `_fclose`, `_puts`, `_ftell`, `_fseek`,
`_fseeko`, `_fputc`, `_rewind`, `_sscanf`, `___error` (errno); regular bind `dyld_stub_binder`.
