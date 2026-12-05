# FSRef lookup, catalog info, folder discovery, file URLs and read-only copies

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

With both guest file descriptors occupied, the client calls `FSFindFolder`
for local Applications, first without creation and then with it requested.
In both cases the returned FSRef must produce a CFURL whose filesystem path
is exactly `/Applications`, including the terminating NUL. User Trash is
absent: lookup must return `fnfErr` without creation and `wPrErr` with
creation, leaving all 80 bytes of the output FSRef untouched on each refusal.
A null output pointer for local Applications must return `paramErr`.

With both descriptors still open, `FSPathMakeRefWithOptions` must identify
`Data` as a file and its exact parent `Resources` as a directory.
The default and no-follow-leaf options must produce identical refs for `Data`.
The host sibling `Omitted` and the partial component `Contents/Resource` must
both return `fnfErr`.

The client creates a URL from each of those two selected FSRefs with
`CFURLCreateFromFSRef` and calls `CFURLCopyResourcePropertyForKey` on each URL.
`kCFURLIsDirectoryKey` must return false for `Data` and true for `Resources`;
`kCFURLIsAliasFileKey` must return false for both. The client repeats the
directory lookup with the compiler literal `CFSTR("NSURLIsDirectoryKey")`
instead of the imported key. It supplies an error pointer for the imported
directory key and passes `NULL` for the other two calls. Each call must succeed
with a non-null CFBoolean; the client checks its type and value, then releases it.

Before closing either descriptor, the client calls `FSGetCatalogInfo` on
`Data` and `Resources`. It requests `volume` and `nodeFlags` separately and
together. Both refs must report the same nonzero `FSVolumeRefNum`; its value
is otherwise opaque. Only `Resources` may have `kFSNodeIsDirectoryMask` set.
The client checks only requested fields. The call also succeeds without a
catalog output buffer, leaves the LP64 `FSSpec` buffer untouched, and accepts
`kFSCatInfoNone` with no outputs.

A zeroed or null FSRef, a request for `kFSCatInfoNodeID` (alone or mixed
with supported fields), or a request for the name or parent FSRef must each
return `paramErr`. The client compares every supplied output buffer with its
original bytes on each refusal.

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
bash fixtures/darwin-fsref/rebuild.sh "$work/apple-cli/apple-sdks/MacOSX10.12.sdk" "$work/catalog-fixture"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/catalog-fixture/fsref.macho"
```

The rebuild compares the 18,320-byte x86_64 PIE byte-for-byte with `fsref.macho`
(SHA-256 `dd82039a62c6b51d0045e12e987e7dcc8fc97ec1d3fcc50ff86582b2b51470c6`).
`_FSGetCatalogInfo`, `_FSFindFolder`, `_FSPathMakeRef`, `_FSPathMakeRefWithOptions`
and `_FSCopyObjectSync` bind to CoreServices. `_kCFURLIsDirectoryKey` and
`_kCFURLIsAliasFileKey` are CoreFoundation data imports in `__got`; the
compiler literals bind `___CFConstantStringClassReference` in `__cfstring`.
`_CFURLCopyResourcePropertyForKey`, `_CFBooleanGetTypeID` and `_CFBooleanGetValue`
are lazy CoreFoundation function imports, as are the other URL and CF lifetime
functions. File access, memory operations and output bind to libSystem.
No SDK files are distributed here.
