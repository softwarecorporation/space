# FSRef to file URL for a selected bundle resource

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
client releases the remaining reference before printing `fsref ok`.

## Rebuild and inspect

Use Clang/LLD 19.1.7 and the [macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check)
at `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-fsref/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/fsref-rebuild"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/fsref-rebuild/fsref.macho"
```

The rebuild compares the 13,008-byte x86_64 PIE byte-for-byte with `fsref.macho`
(SHA-256 `860fe62165db81889e857fc0425846b2182124693f529bd56d78743f90456768`).
`_FSPathMakeRef` binds to CoreServices; `_CFURLCreateFromFSRef`,
`_CFURLGetFileSystemRepresentation`, `_CFURLGetTypeID`, `_CFGetTypeID`,
`_CFRetain` and `_CFRelease` bind to CoreFoundation. `_puts` and
`dyld_stub_binder` bind to libSystem. No SDK files are distributed here.
