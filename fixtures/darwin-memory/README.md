# Darwin libSystem memory client

`memory.macho` is a thin x86_64 macOS 10.12 PIE. Run it without arguments:
success prints `Darwin memory: PASS` followed by LF and exits 0. A failed
check returns its number instead of printing PASS.

| Status | Check |
| --- | --- |
| 1 | `memcpy` copies eight distinct bytes. |
| 2–3 | `memmove` shifts six overlapping bytes right two places, then left two places. |
| 4 | `memset` stores the low byte of `0x1ab`. |
| 5 | `memcmp` orders `0x80` above `0x7f` in both argument orders and ignores bytes beyond the count. |
| 6 | `strlen` stops at the first NUL, including for an empty string. |
| 7–8 | `bzero` and `__bzero` clear exactly seven and eleven bytes respectively. |
| 9 | `memset_pattern16` repeats a 16-byte pattern for 37 bytes starting one byte past a 16-byte boundary. |
| 10 | `__memset_chk` accepts seven bytes at an exact bound of seven and stores the low byte of `0x1fe`. |
| 11 | The checked call unexpectedly returned in `overflow` mode. |
| 12–13 | Unexpected arguments or a `puts` error. |
| 14 | `strcmp` or `strncmp` compared signed bytes, read past NUL, or ignored the length limit. |
| 15 | `floor` returned the wrong value for a signed fraction, subnormal, negative zero, large integer, infinity or NaN. |
| 16 | `strcoll` did not apply C-locale ordering to case, a high byte, a prefix or a terminating NUL. |

Each ordinary write checks all 48 bytes of backing storage, including the
guards. Functions returning a destination pointer must return the original
destination. The byte oracle uses volatile reads, not the imported `memcmp`.

With the sole argument `overflow`, the client requests two bytes from
`__memset_chk` with an explicit bound of one. Both bytes exist in storage;
the test does not rely on a page fault. The Space provider must terminate
the client with status **127**, without printing PASS. No client path
returns 127. Native macOS may report a fortify abort differently.

## Rebuild and inspect

Use Debian Clang and LLD 19.1.7 and the [pinned macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-memory/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/memory"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/memory/memory.macho"
```

The script compares its output byte-for-byte with the included fixture.
The only dylib is `/usr/lib/libSystem.B.dylib`. Its ordinary GOT binds are
`_floor`, `_strcmp`, `_strncmp`, `_strcoll`, `_memcpy`, `_memmove`, `_memset`, `_memcmp`, `_strlen`, `_bzero`, `___bzero`,
`_memset_pattern16`, `___memset_chk`, and `dyld_stub_binder`. `_puts` is the
only lazy bind. Volatile function pointers keep the library calls observable;
no replacement routines, custom entry point, or protection overrides are used.

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| `memory.c` | 3,734 | `e9d30b997e0347b6049d3f0a7cf013da41666a6e044446aa538770d1901707fb` |
| `memory.macho` | 13,160 | `e69fd678fe19c1dc80f94ca18f07afa89455d752cdcf5c94d09d981d2c9240e9` |
