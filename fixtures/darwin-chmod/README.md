# Darwin `chmod`, `lchmod` and `fchown`

The client uses `O_EXCL` to create a regular scratch file without reusing an
existing path. `chmod` and `lchmod` each switch new opens between read-only
and write-only, then deny both at `0000` and `0066`. At `0000` a second
exclusive create still gets `EEXIST`, and the original descriptor can still
write and read its byte. Space has no symlinks; this is not a symlink test.

```text
space> darwinrun chmod --space /tmp/mode /Applications/Mode.app/Contents/Resources/Marker
chmod ok
darwin: process exit 0
```

`--space` additionally checks `/` (`EROFS`), `/tmp` (`EPERM`), the unlinked
scratch name (`ENOENT`) and mode `04000` (`ENOTSUP`, previous read-only
access unchanged). It checks that `0700` still denies `X_OK` through the
x86_64 Darwin access syscall, without importing `_access`.

The last `--space` argument names a sealed file selected from the bundle.
On scratch, `fchown` accepts `0` (the synthetic owner or group) or the
32-bit `-1` sentinel (keep that ID) independently for each argument. Other
IDs get `EPERM`. The scratch descriptor accepts `fchown` after unlink but
returns `EBADF` after close. The sealed descriptor returns `EROFS` even when
both arguments request no change.

On Intel macOS or with Rosetta, use a **non-root** account and an absolute
path in a private directory without inherited ACLs. From the repository root:

```sh
(
  set -eu
  test "$(id -u)" != 0
  dir=$(mktemp -d /tmp/space-chmod.XXXXXXXX)
  trap 'rmdir "$dir"' EXIT
  fixtures/darwin-chmod/chmod.macho --native "$dir/file"
)
```

`--native` never calls `fchown` or tries to change `/` or `/tmp`. Either mode
prints `chmod ok` only on success. Exit 3 means exclusive creation failed; 11–19 and 21–29
identify the failed check in `check_mode` for `chmod` and `lchmod` respectively.
Exits 40–44 identify failed `fchown` checks: keeping IDs, refusing transfers,
sealed file, unlinked file and closed descriptor, respectively.

Rebuild with Clang/LLD 19.1.7 and the [pinned macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check).
The script compares the resulting x86_64 Mach-O to the fixture byte for byte:

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-chmod/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/chmod-rebuilt"
```
