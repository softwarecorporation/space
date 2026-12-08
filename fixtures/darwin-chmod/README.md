# Darwin `chmod` and `lchmod`

Both SDK calls change a regular scratch file. The client uses `O_EXCL` so an
existing path is never reused. Each call switches new opens between read-only
and write-only, then denies both at `0000` and `0066`. At `0000` a second
exclusive create still gets `EEXIST`, and the original descriptor can still
write and read its byte. Space has no symlinks; this is not a symlink test.

```text
space> darwinrun chmod --space /tmp/chmod-test
chmod ok
darwin: process exit 0
```

`--space` additionally checks `/` (`EROFS`), `/tmp` (`EPERM`), the unlinked
scratch name (`ENOENT`) and mode `04000` (`ENOTSUP`, previous read-only
access unchanged). It checks that `0700` still denies `X_OK` through the
x86_64 Darwin access syscall, without importing `_access`.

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

`--native` never tries to change `/` or `/tmp`. Either mode prints `chmod ok`
only on success. Exit 3 means exclusive creation failed; 11–19 and 21–29
identify the failed check in `check_mode` for `chmod` and `lchmod` respectively.

Rebuild with Clang/LLD 19.1.7 and the [pinned macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check).
The script compares the resulting x86_64 Mach-O to the fixture byte for byte:

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-chmod/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/chmod-rebuilt"
```
