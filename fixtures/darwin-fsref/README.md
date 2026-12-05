# FSRef lookup, file URLs and read-only copies

The `bundle-fsref` gate in `scripts/check-foreign-syscalls.sh` installs this
SDK-linked client as `Reader.app/Contents/MacOS/Reader`. It looks up the
actual `/Applications/Reader.app/Contents/Resources/Data`: 48 path bytes,
49 including the trailing NUL. The absent sibling `No` must return `fnfErr`
(-43). On a second boot, with the same host bundle but without
`--bundle-resource Data`, `Data` must also return `fnfErr`.

With `Data` selected, the client checks the directory flag, clears the input
path before creating the URL, and checks the URL's nonzero Core Foundation
type ID. It then clears the input FSRef; creating another URL from those zero
bytes must fail. After retaining the original URL and releasing its create
reference, the client tests a 48-byte buffer (failure) and a 49-byte buffer
(success, including the NUL). Sentinels check the bounds on each call. The
client then releases the remaining reference.

With both guest file descriptors occupied, `FSPathMakeRefWithOptions` must
identify `Data` as a file and its exact parent `Resources` as a directory.
The default and no-follow-leaf options must produce identical refs for `Data`.
The host sibling `Omitted` and the partial component `Contents/Resource` must
both return `fnfErr`.

The client asks `FSCopyObjectSync` to copy `Data` under the name `Copy`.
Copying into `Resources` must return `wPrErr` (-44); copying into `Data`
must return `dirNFErr` (-120). A null source or destination must return
`paramErr` (-50). Each call must leave all 80 target-ref bytes unchanged.
After closing both descriptors, the client checks that `Resources/Copy` is
absent and reopens `Data` to read its original seven bytes (`ABCDEF\n`).
Only then does it print `fsref ok`.

## Rebuild and inspect

Use Clang/LLD 19.1.7 and the [macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check)
at `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```sh
work=.amp/in/orb-backup
bash fixtures/darwin-fsref/rebuild.sh "$work/apple-cli/apple-sdks/MacOSX10.12.sdk" "$work/fs-copy"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/fs-copy/fsref.macho"
```

The rebuild compares the 13,480-byte x86_64 PIE byte-for-byte with `fsref.macho`
(SHA-256 `f052a35832828f6cef06783b7fb683a32c9ea598d2a6b4b9eef3edeadbe6299b`).
`_FSPathMakeRef`, `_FSPathMakeRefWithOptions` and `_FSCopyObjectSync` bind to
CoreServices. The URL, retain/release and constant-string imports bind to
CoreFoundation; file access, memory comparison and output bind to libSystem.
No SDK files are distributed here.
