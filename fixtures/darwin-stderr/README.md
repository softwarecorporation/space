# Darwin stderr client

Run `stderr.macho` twice, without arguments. Each launch must exit 0 with
these exact, separate outputs:

| Stream | Bytes |
| --- | --- |
| stdout | `Darwin stderr: PASS` followed by LF (20 bytes) |
| stderr | `45 00 80 52 ff 0a` (hex, 6 bytes) |

`main` reads the SDK's `stderr` pointer, stores NULL, checks the slot, and
restores and checks the original pointer before calling any stdio function.
Volatile slot accesses keep both stores and readbacks in the executable.
The restored stream must have fd 2, with neither error nor EOF set before
or after output. `fwrite` must return 0 for zero items and 2 (not 4) for
two two-byte items. `fputc(0x1ff, stderr)` must write and return `0xff`.

## Reproduce and check

Use Debian Clang and LLD 19.1.7 and the [macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`:

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-stderr/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/stderr-rebuild"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/stderr-rebuild/stderr.macho"
```

The script compares the rebuilt x86_64 PIE byte-for-byte with the included
12,848-byte executable (SHA-256 `7d5a98d8318796bfba1310c0512a58302c66ddc35c30abf3907b4b47db5b5940`).
It links only `/usr/lib/libSystem.B.dylib`. `___stderrp` and `dyld_stub_binder`
are ordinary GOT binds; `_fileno`, `_ferror`, `_feof`, `_fwrite`, `_fputc`
and `_puts` are lazy binds. `-fno-builtin` preserves the zero-count call.

On a Mac capable of running x86_64 executables, compare each launch's raw
stdout and stderr independently; a nonzero exit also fails the check:

```bash
bash fixtures/darwin-stderr/check-output.sh fixtures/darwin-stderr/stderr.macho "$work/stderr-captures"
```
