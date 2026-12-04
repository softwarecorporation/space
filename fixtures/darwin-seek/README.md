# Seek on an immutable Darwin bundle resource

Install `seek.macho` as the bundle executable registered as `seek`. Copy
[`Data`](Data) unchanged to `Reader.app/Contents/Resources/Data` and package
it with `--bundle-resource Data`. Its seven bytes are `ABCDEF` followed by LF.
Expected guest exchange:

```text
space> darwinrun seek /Applications/Reader.app/Contents/Resources/Data
seek ok
darwin: process exit 0
```

The probe opens the same path twice with `O_RDONLY`. On the first descriptor,
it seeks from the start, current position and end, and checks the bytes read.
Seeking beyond EOF must succeed; a read there must return zero without moving
the cursor. Seeking to `2^32 + 1` and then back with a negative relative offset
tests both the return value and the stored 64-bit position. A negative result
and an invalid `whence` must each fail with `EINVAL` and leave the next byte
unchanged.

The second descriptor reads `A` while the first is beyond EOF. On Darwin it
then requests a relative seek by `INT64_MAX` from position 1: `lseek` must
return −1 with `EOVERFLOW` (84 in the SDK). Its next read must yield `B`.
The probe prints success only after both descriptors close. An absent file
exits 2; replacing `E` with `!` exits 12. Neither prints a success line.

## Rebuild and inspect

From the repository root, use Debian Clang and LLD 19.1.7 and the
[pinned macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check) at
`041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. No SDK files are included.

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-seek/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/seek-rebuild"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/seek-rebuild/seek.macho"
```

The script compares the x86_64 PIE byte-for-byte with `seek.macho` (SHA-256
`a450fc2423954082eb1bad7a5fb374e2b8bc9f1ced9e3557ec3e9f7057007a15`). Its only
dylib is `/usr/lib/libSystem.B.dylib`; imports are `_open`, `_lseek`, `_read`,
`_close`, `___error`, `_puts` and `dyld_stub_binder`.

For a Linux reference run, compile `seek.c` with the host C compiler and pass
the absolute path to `Data`. This skips the Darwin-specific overflow check;
Linux need not return the same errno. It does not run the Mach-O or test Space.
