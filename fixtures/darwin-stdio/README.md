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
read. Both closes must succeed before the probe prints `stdio ok` and LF.
An absent file exits 2; changing only the final byte exits 11. Neither case
prints a success line. This tests the EOF/error distinction, not recovery
from an I/O error.

## Reproduce the executable

Use Debian Clang and LLD 19.1.7 and the [macOS 10.12 SDK checkout](../darwin-cli/README.md#rebuild-and-check)
at `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. No SDK files are included.

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-stdio/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/stdio-rebuild"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/stdio-rebuild/stdio.macho"
```

The script checks byte identity against the included 12,776-byte x86_64 PIE
(SHA-256 `d50fc6b7ae04eaa282345e8c45fa36e4eb0c37f80a9b89f11983611abb990b7c`).
The only dylib is `/usr/lib/libSystem.B.dylib`: lazy imports `_fopen`,
`_fread`, `_ferror`, `_feof`, `_fclose`, `_puts`; regular bind `dyld_stub_binder`.
