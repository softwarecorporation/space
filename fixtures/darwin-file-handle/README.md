# NSFileHandle descriptor ownership

Run `fixtures/darwin-file-handle/file-handle.macho` without arguments on macOS
and use the same x86_64 executable as the Space Darwin guest. Leave stdout and
stderr open for writing. Both runs look up absolute paths; the working
directory and the executable's location do not affect lookup.

| Path | macOS setup | Space bundle setup |
| --- | --- | --- |
| `/Applications/Reader.app/Contents/Resources/Data` | Regular file containing exactly `hello` (five bytes, no LF) | Select the same five-byte resource |
| `/Applications/Reader.app/Contents/Resources/Omitted` | Must not exist | Leave unselected |

On success the process exits **0**. It calls `write(2)` first on the descriptor
from `+fileHandleWithStandardOutput`, then on the descriptor from
`+fileHandleWithStandardError`. The exact client output is one line per stream:

| Stream | Bytes (C string notation) |
| --- | --- |
| stdout | `"NSFileHandle: stdout\n"` |
| stderr | `"NSFileHandle: stderr\n"` |

On macOS 27.2 the client exited 0 and both streams matched separately. In
Space under QEMU it exited 0 twice in one boot; the serial console showed both
lines per launch. The sibling file existed on the packager but was not selected.

Two handles for `Data` are open at once. POSIX reads consume `he` from the
first, `h` from the second, then `llo` from the first. After `-closeFile` on
the first handle, a read on its saved descriptor must fail with `EBADF`.
A fresh handle must reuse that descriptor number. Sending `-closeFile` again
to the old object must leave both live handles readable: the replacement
yields `hello`, the second yields `ello`, and both reach EOF. The client
never sends `-fileDescriptor` to a closed handle or requires a particular
resource descriptor number.

| Failure exit | First failed check |
| --- | --- |
| 1 | Standard handle missing or its descriptor is not stdout/stderr respectively |
| 2 | Opening `Omitted` returned a non-nil handle |
| 3 | Opening `Data` twice did not return two distinct non-nil handles |
| 4 | The two descriptors are negative or equal |
| 5 | Interleaved reads did not return `he`, `h`, `llo` |
| 6 | Read after the first close did not return −1 with `EBADF` |
| 7 | Reopen did not return a distinct non-nil replacement handle |
| 8 | Replacement did not reuse the first descriptor |
| 9 | Read after the old handle's second close did not return `hello` and `ello` |
| 10 | Extra read on either live descriptor did not return zero at EOF |
| 11 | Read on either final descriptor after close did not return −1 with `EBADF` |
| 12 | Stdout write failed or was short |
| 13 | Stderr write failed or was short |

Exits 1–11 produce no client output. For exit 12, stdout may contain a prefix
of its line and stderr is empty. For exit 13, stdout is complete and stderr
may contain a prefix of its line.

## Rebuild and inspect

From the repository root, with Clang and LLD 19.1.7 and the
[pinned macOS 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-file-handle/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/file-handle-rebuilt"
llvm-nm-19 -um "$work/file-handle-rebuilt/file-handle.macho"
llvm-objdump-19 --macho --section=__TEXT,__objc_methname "$work/file-handle-rebuilt/file-handle.macho"
```

The script compares the rebuilt PIE byte-for-byte with `file-handle.macho`
(SHA-256 `afa835ef70ba066fc410d9a5e7d55e436e7153a23ba99c5213ac1b3b961c67b9`).
The binary imports `NSFileHandle` from Foundation and sends all five selectors
through `_objc_msgSend`. It imports POSIX `read` and `write`, not `open` or
`close`: resource access and ownership go through the Foundation handles.
