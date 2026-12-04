# Executable path from dyld and the Darwin launch stack

`execpath.macho` is a thin x86_64 macOS console executable. It reads the path
two ways: `_NSGetExecutablePath` from the SDK's `<mach-o/dyld.h>`, and the
`executable_path=` entry in `main`'s fourth argument (the `apple` vector).
Both must agree byte-for-byte with the absolute path supplied in `argv[1]`.
`argv[0]` must be a different, nonempty name.

On an x86_64 Mac, from the repository root, pass the absolute path to `exec`
but set `argv[0]` to an unrelated name:

```bash
exe="$(pwd -P)/fixtures/darwin-execpath/execpath.macho"
/bin/bash -c 'exec -a decoy "$1" "$1"' _ "$exe"
```

Success prints exactly `Executable path: PASS` followed by LF and exits 0.
For a negative control, keep the executable and `argv[0]` unchanged but pass
a different expected path: `/bin/bash -c 'exec -a decoy "$1" /wrong' _ "$exe"`.
Expect nonzero status and no PASS line. For a retitled Space bundle, use the
same binary and supply the new **guest executable** path, not the bundle root
or the build host's path. No bundle or path is baked into the probe.

| Status | Failing check |
| --- | --- |
| 1 | Expected one absolute path argument and a distinct, nonempty `argv[0]`. Each must fit in 4096 bytes including NUL. |
| 2 | Null destination and zero capacity must return −1 and report the path size including NUL. |
| 3 | A destination one byte too small must return −1 and report the full size. |
| 4 | The short call changed a sentinel byte in or adjacent to the destination. |
| 5 | Retrying with exactly the reported capacity must return 0 without changing that capacity. |
| 6 | Returned bytes differ from `argv[1]`, including its terminating NUL. |
| 7 | A guard immediately before or after the exact-sized destination or the 32-bit capacity field changed. |
| 8 | The `argv[0]` pointer or its NUL-terminated contents changed during the calls. |
| 9 | `puts` reported an output error. |
| 10 | The API checks passed, but scanning `apple` to its null terminator found no exact `executable_path=<argv[1]>` entry. |

The probe does not require `executable_path=` to be the first entry. A Mac
with a historical unkeyed `apple` layout can fail check 10 even if its dyld
API works. The returned path need not be canonical; the invocation above uses
an absolute spelling without symlinks. The 4096-byte input limit belongs to
the probe, not to dyld. The short-buffer sentinel check measures observable
behavior; the SDK header specifies the return value and required capacity
on failure, not the contents of a rejected buffer.

## Rebuild and inspect

Use the same Debian Clang and LLD 19.1.7 (`19.1.7-3+b1`) and
[macOS 10.12 SDK checkout](../darwin-cli/README.md#rebuild-and-check) as the
[Objective-C fixture](../darwin-objc/README.md#rebuild). The pinned SDK
revision is `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`; only its `usr/include`
and `usr/lib` trees are needed. From the repository root:

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-execpath/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/execpath"
sha256sum "$work/execpath/execpath.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/execpath/execpath.macho"
```

The rebuild compares byte-for-byte with the included 12,704-byte PIE, SHA-256
`bb8d41e41fc01ee1b991adbe26cad1e33f850ba33b5b21c54171bd968c80f052`.
The sole dylib is `/usr/lib/libSystem.B.dylib`. Its only lazy imports are
`__NSGetExecutablePath` and `_puts`; the linker adds `dyld_stub_binder` in
the GOT. No replacement API, custom entry point, or SDK library code is
embedded. Rebuilding and inspecting the image does not execute it.
