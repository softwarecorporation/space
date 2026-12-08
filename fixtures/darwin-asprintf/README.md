# Darwin allocating string formatting

`asprintf.macho` is an x86_64 macOS 10.12 PIE linked against the SDK's
libSystem. Pass exactly one argument: `check` on any supported host, or
`space` to include the Space guest heap exhaustion check. Success in either
mode prints exactly `Darwin asprintf: PASS` followed by LF, with no stderr,
and exits 0. Bad arguments exit 1 with no output.

| Failure status | Check |
| --- | --- |
| 2 | `_Tt%cSs%zu%.*s%s` returns 22 and allocates `_TtCSs4294967297AppBox`. The `size_t` exceeds 32 bits; `Box` is the fifth vararg and travels on the x86_64 stack. |
| 3 | `%.*s.%.*s` returns 11 and allocates `Sparkle.Key`. Negative precision takes all of `Sparkle`; precision three takes only `Key` from `KeyExtra`. |
| 4 | `%.*s` with zero precision returns 0 and allocates an empty string. |
| 5–6 | All three pointers are non-null and distinct, and their terminated contents coexist. The client modifies the second result, frees the first and third, rechecks the second, then frees it. |
| 7 | `space` only: two 2,048-byte strings require 4,097 bytes including NUL, exceeding the 3,840-byte guest heap. With errno initially zero and the result pointing to a non-null sentinel, `asprintf` must return −1, set `errno` to `ENOMEM`, and set the result to NULL. |
| 8 | `puts` failed. |

The precision-three input in the first call is a client-owned three-byte array
with no terminating NUL. Nothing in this executable requires a private runtime
address or guard page. It checks the bounded result; it does not detect a
discarded read beyond the array if the adjacent byte is mapped.

Clearing the result pointer on allocation failure is a Darwin contract, not an
assumption about every libc. See Apple's [`printf(3)`](https://github.com/apple-oss-distributions/Libc/blob/337e89574a59b5259d3c953a425bbd3bb2ffff04/stdio/FreeBSD/printf.3#L122-L140)
and [`vasprintf.c`](https://github.com/apple-oss-distributions/Libc/blob/337e89574a59b5259d3c953a425bbd3bb2ffff04/stdio/FreeBSD/vasprintf.c#L50-L65).

## Rebuild and inspect

Use Debian Clang and LLD 19.1.7 with the [pinned macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check).
From the repository root:

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-asprintf/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/asprintf-rebuild"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/asprintf-rebuild/asprintf.macho"
```

The rebuild compares byte-for-byte against `asprintf.macho` (12,872 bytes;
SHA-256 `476eab0c01700418c4c196a56225b76aaa8956fe7b4b080e712f090f9c884a3e`).
Its sole dylib is `/usr/lib/libSystem.B.dylib`; `_asprintf` and `_free` are
ordinary library calls via lazy binds.
