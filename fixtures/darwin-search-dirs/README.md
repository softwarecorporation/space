# Foundation search directories

`search-dirs.macho` asks `NSSearchPathForDirectoriesInDomains` for user
caches and local applications with `expandTilde:YES`. It calls `count`,
`objectAtIndex:` and `UTF8String` through the SDK's Objective-C interfaces.

`scripts/check-foreign-syscalls.sh` packages the same executable three ways:

| Image | Guest argument | Expected local applications |
| --- | --- | --- |
| Standalone Mach-O | `empty` | Non-nil, zero entries |
| `Search.app` without selected resources | `empty` | Non-nil, zero entries |
| `Search.app` with `--bundle-resource Marker` | `selected` | One entry, `/Applications` |

User caches and user-domain applications must be non-nil and empty in all
three cases. An all-domains application search with `expandTilde:NO` must
have the same count as the local applications search. In the selected
case the client compares the returned UTF-8 bytes, prints them and uses them as
the prefix for opening `Search.app/Contents/Resources/Marker`. It reads the
packaged byte `S`. In the other two cases opening that file must fail. This
tests Space's selected resource namespace, not the host's Applications folder.

With the additional argument `bounds`, the client runs those same checks, prints
`index at count`, then calls `[apps objectAtIndex:[apps count]]`. Space must stop
the guest with status 127; the client itself returns 6 if the send returns.
Each bounds run is followed by a normal launch that must succeed.

## Rebuild and verify

From the repository root, using LLVM 19 and the [macOS 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
bash fixtures/darwin-search-dirs/rebuild.sh \
  .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk \
  .amp/in/orb-backup/search-dirs-fixture/rebuilt
```

The script checks the Foundation function and libobjc dispatch imports, then
compares the result byte-for-byte with the fixture. The guest assertions run
separately with `bash scripts/check-foreign-syscalls.sh`.
