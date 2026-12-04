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
the cursor. The probe passes the result of `strtoull("4294967297", &end, 10)`
to `lseek`, checks that it reached `2^32 + 1`, then seeks back with a negative
relative offset. A negative position and an invalid `whence` must each fail
with `EINVAL` and leave the next byte unchanged.

The second descriptor reads `A` while the first is beyond EOF. On Darwin it
then requests a relative seek by `INT64_MAX` from position 1: `lseek` must
return −1 with `EOVERFLOW` (84 in the SDK). Its next read must yield `B`.
The probe prints success only after both descriptors close. An absent file
exits 2; replacing `E` with `!` exits 12. Neither prints a success line.

XAR uses `strtoull` for checksum offsets and lengths. This probe exercises
that numeric API, not archive parsing or checksum verification. It distinguishes
exact `ULLONG_MAX` (preserve errno) from overflow (return the same limit, set
`ERANGE`, and consume all remaining digits). It checks inferred hex, octal and
decimal bases, whitespace and signs, an incomplete `0x` prefix, and base 36
with no `endptr`. With no digits or an invalid base, Darwin must return zero,
set `EINVAL` and point `endptr` back to the original string.

## Rebuild and inspect

From the repository root, use Debian Clang and LLD 19.1.7 and the
[pinned macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check) at
`041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. No SDK files are included.

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-seek/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/seek-rebuild"
llvm-objdump-19 --macho --section-headers --dylibs-used --rebase --bind --lazy-bind "$work/seek-rebuild/seek.macho"
llvm-objdump-19 --macho -d "$work/seek-rebuild/seek.macho" | grep 'symbol stub for: _strtoull'
```

The script compares the x86_64 PIE byte-for-byte with `seek.macho` (SHA-256
`70c4dc291c30a0762e5f034742d280cec3f15537ad4812ac0384d7cf02fb9bf0`). Its only
dylib is `/usr/lib/libSystem.B.dylib`; imports are `_open`, `_lseek`, `_read`,
`_close`, `___error`, `_strtoull`, `_puts` and `dyld_stub_binder`.
`-fno-builtin-strtoull` keeps all ten calls in the executable. `_strtoull` adds
one lazy symbol pointer without adding a section or a new fixup kind.

For a Linux reference run from the same directory:

```bash
cc -std=c11 -O2 -Wall -Wextra -Werror -fno-builtin-strtoull fixtures/darwin-seek/seek.c -o "$work/seek-host-probe"
"$work/seek-host-probe" "$PWD/fixtures/darwin-seek/Data"
```

This skips Darwin's `lseek` overflow check and does not assert its errno for
no digits or its `endptr` for an invalid base. It does not run the Mach-O or
test Space.
