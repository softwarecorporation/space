# Darwin pathname extended attributes

This macOS 10.12 x86-64 SDK client takes the guest path of a selected
one-byte resource containing `M`. It calls libSystem's `getxattr` (BSD 234)
as both a size probe and a value read, and `removexattr` (BSD 238).

| Guest path | Lookup | Removal |
| --- | --- | --- |
| Selected `SPBFILE1` file or a synthetic directory | `ENOTSUP` | `EROFS` |
| Private, newly created `/tmp` file | `ENOATTR` | `ENOATTR` |
| Missing or unselected path | `ENOENT` | `ENOENT` |

`SPBFILE1` carries bytes and a path, not extended attributes. `ENOTSUP` is
not evidence that an attribute is absent. Only a private scratch file has a
known empty attribute set. The guest accepts position zero and options zero
or `XATTR_NOFOLLOW`; it has neither symlinks nor resource-fork offsets. The
path and the nonempty UTF-8 name must be readable, NUL-terminated guest
strings. The name limit is `XATTR_MAXNAMELEN` (127 bytes excluding NUL).
No successful read or removal is implemented. Errors never copy value bytes.

The signed Spectacle 1.2 Sparkle dylib probes `com.apple.quarantine` with
`getxattr(path, name, NULL, 0, 0, XATTR_NOFOLLOW)`. Its retrieval block
tests only the sign of the result. That collapses unsupported lookup into
the same false result as absence **inside Sparkle**, not in Space. Direct
removal on the selected file still fails with `EROFS` and leaves its bytes
unchanged. Neither call reaches the host or grants updater authority.

`scripts/check-foreign-syscalls.sh` packages the fixture and expects two
`xattr ok` / `darwin: process exit 0` pairs from consecutive launches. The
page-edge case uses the last two bytes of this libSystem-only Space guest's
private mapping; run it in the guest, not on the host. To rebuild and compare:

```sh
bash fixtures/darwin-xattr/rebuild.sh /path/to/MacOSX10.12.sdk "$work/rebuild"
```
