# Reading bundle resources through Darwin file descriptors

`bundle-read.macho` is an x86_64 macOS command-line probe. In single-file mode, give it the
absolute path to a nonempty regular file whose contents won't change during
the run. An optional second path must not exist. On success the probe prints
the 32-bit FNV-1a hash of the first file as eight lowercase hex digits and LF,
then exits 0. It doesn't assume a particular file descriptor number.

The first pass reads through EOF, reads again to check that EOF persists,
closes the descriptor, then checks that a one-byte read fails with `EBADF`.
It reopens the same path twice. One descriptor reads up to 256 bytes ahead;
the other catches up in reads of at most 73 bytes. The bytes must match,
both streams must reach EOF at the same position, and the reopened stream
must match the first pass in both length and hash. If given the absent path,
`open` must return −1 with `ENOENT` before the probe prints the hash.

## Reference run

On an x86_64 Mac, run this from the repository root. The binary itself is a
non-uniform, multi-chunk test file; the executable and input need not be the
same file in other runs.

```bash
exe="$(pwd -P)/fixtures/darwin-bundle-read/bundle-read.macho"
"$exe" "$exe" "$exe.absent"     # expect 2c5899da and exit 0
"$exe" "$exe" "$exe"            # expect no output and exit 7
```

## Two different resources on Space

Pass three absolute guest paths: two different nonempty files, then a path
that does not exist. The probe opens both files simultaneously and alternates
reads of up to 256 and 73 bytes, continuing to read the longer stream after
the other reaches EOF. It prints the two FNV-1a hashes in argument order,
one eight-digit lowercase hex line per file. Compare both lines against
hashes computed from the original bytes; use different, multi-chunk inputs
so that an implementation returning the same resource twice cannot pass.

Before opening the pair, it checks `ENOENT` on the absent path and `EROFS`
on an `O_WRONLY` open of **each** packaged file (no truncation or writes).
With both descriptors live, a third read-only open of the first file must
fail with `EMFILE`. Read-only bundle resources and the two-slot limit are
**Space-specific**, not general macOS file semantics. The single-file modes
do not require either restriction.

For example, package `Base.lproj/Menu.nib` containing the Python bytes
`bytes(range(256))*19 + b'\x07\0end'` and `B` containing `b'Space\0'*35 + b'\xff'`
under `R.app/Contents/Resources`. The exact guest exchange is:

```text
space> darwinrun pair /Applications/R.app/Contents/Resources/Base.lproj/Menu.nib /Applications/R.app/Contents/Resources/B /absent
d57318df
0e9febd4
darwin: process exit 0
```

Swapping the first two paths must swap the output lines. Passing an existing
resource as the third path must produce no hashes and exit 7.

**Names with spaces:** `darwinrun` splits on ASCII space and does not parse
shell quotes. To test lookup independently of shell tokenization, compile a
scratch client with the two names as ordinary C string literals. For example,
save this as `literals.c` in the scratch build directory:

```c
#define main argv_probe
#include "bundle-read.c"
#undef main

int main(void) {
    return two_resources("/Applications/R.app/Contents/Resources/First file.bin",
                         "/Applications/R.app/Contents/Resources/Other file.bin",
                         "/absent");
}
```

Use the compile and link commands from `rebuild.sh`, adding
`-Ifixtures/darwin-bundle-read` and compiling `literals.c` instead of
`bundle-read.c`. Put this alternate executable in the scratch bundle, and
package the same bytes under `First file.bin` and `Other file.bin`, respectively.
`darwinrun literal` (no path arguments) must print the same two lines and
exit 0. The checked-in Mach-O has no bundle paths baked in.

| Exit | Failed check |
| --- | --- |
| 1 | Argument count or absolute input path |
| 2 | Open of the input file |
| 3 | Primary read returned an error or oversized count |
| 4 | Subsequent read at EOF returned nonzero |
| 5 | Close of an open descriptor |
| 6 | Length or hash after reopening |
| 7 | Missing-path result or errno |
| 8 | `putchar` returned an output error |
| 9 | Simultaneous descriptors disagreed on bytes, length, or EOF |
| 10 | Just-closed descriptor did not reject the read with `EBADF` |
| 11 | Empty input (cannot exercise offsets) |
| 12 | Packaged file's write-only open did not fail with `EROFS` |
| 13 | Third read-only open did not fail with `EMFILE` |

For a Space integration gate, put the probe in a test `.app` and pass an
absolute guest resource path. Compare its printed hash with one computed
independently from the source bytes. Reading a release nib this way tests
byte access, not nib decoding, AppKit, or execution of Spectacle.

## Rebuild and inspect

Use Debian Clang and LLD 19.1.7 (`19.1.7-3+b1`) and the
[pinned macOS 10.12 SDK checkout](../darwin-cli/README.md#rebuild-and-check)
at `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`, as for
[darwin-execpath](../darwin-execpath/README.md#rebuild-and-inspect).

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-bundle-read/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/bundle-read"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/bundle-read/bundle-read.macho"
```

The script compares the output byte-for-byte with the included 17,008-byte
PIE (SHA-256 `48686e91eb154e0a4c209d6e76f7ebad0f84ef0d66c532237a2971503bd395d1`).
The sole dylib is `/usr/lib/libSystem.B.dylib`. The lazy imports are `_open`,
`_read`, `_close`, `___error` (the SDK's `errno` accessor), and `_putchar`;
the linker also imports `dyld_stub_binder`. No SDK dylib is bundled.
