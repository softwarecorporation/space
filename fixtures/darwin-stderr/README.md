# Darwin stderr client

Run `stderr.macho` twice, passing the path of a readable file to exercise
the stream-error check. Each launch must exit 0 with these separate outputs:

| Stream | Bytes |
| --- | --- |
| stdout | `Darwin stderr: PASS` followed by LF (20 bytes) |
| stderr | `45 00 80 52 ff 0a` (hex), then the two lines below (69 bytes total) |

```text
Applying version 4294967295.12 patch...
  Modified data (0754)
```

`main` reads the SDK's `stderr` pointer, stores NULL, checks the slot, and
restores and checks the original pointer before calling any stdio function.
Volatile slot accesses keep both stores and readbacks in the executable.
The restored stream must have fd 2, with neither error nor EOF set before
or after output. `fwrite` must return 0 for zero items and 2 (not 4) for
two two-byte items. `fputc(0x1ff, stderr)` must write and return `0xff`.
`fprintf` must return the exact byte counts for unsigned, string, and octal
diagnostics, and zero for an empty string. When a path is supplied, the client
opens it read-only: `fprintf` must then return a negative result, set `EBADF`,
and mark the stream in error. Space runs this check with a bundled resource;
its serial transcript combines stdout and stderr.

## Reproduce and check

Use Debian Clang and LLD 19.1.7 and the [macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`:

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-stderr/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/stderr-rebuild"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/stderr-rebuild/stderr.macho"
```

The script compares the rebuilt x86_64 PIE byte-for-byte with the included
13,032-byte executable (SHA-256 `407781aaa13069e6452eee89c72e3d54e179155f5ce342f7ebd281a060ccdb8b`).
It links only `/usr/lib/libSystem.B.dylib`. `___stderrp` and `dyld_stub_binder`
are ordinary GOT binds; `_fprintf`, `_fileno`, `_ferror`, `_feof`, `_fwrite`,
`_fputc`, `_puts`, `_fopen`, `___error`, and `_fclose` are lazy binds.
`-fno-builtin` preserves the actual formatting and zero-count calls.

On a Mac capable of running x86_64 executables, compare each launch's raw
stdout and stderr independently; a nonzero exit also fails the check:

```bash
bash fixtures/darwin-stderr/check-output.sh fixtures/darwin-stderr/stderr.macho "$work/stderr-captures"
```
