# NSFileManager path queries

`file-manager.macho {data|omitted} [relative]` is an x86_64 macOS 10.12 SDK
client. The first argument names the **only** selected resource (`Data` or
`Omitted`). `relative` uses a disposable tree on macOS and skips the
Space-specific mount checks.

| Path queried | `fileExistsAtPath:` | `isWritableFileAtPath:` |
| --- | --- | --- |
| Selected resource and its `Resources` directory | YES | NO |
| Unselected sibling and never-created `Absent` | NO | NO |
| Temporary directory | YES | YES |
| Temporary file before creation and after unlink | NO | NO |
| Same file created with `0600` | YES | YES |
| Same name recreated with `0400` | YES | NO |

The client first checks that `+defaultManager` returns the same non-nil object
twice. It then queries paths through that object. POSIX `open(O_CREAT|O_EXCL)`
and `unlink` change the namespace independently of Foundation. The client
checks each unlink while the descriptor is still open, then closes it.

## Space gate

Run `scripts/check-foreign-syscalls.sh` with `IN` set to the source-built
Inauguration compiler. The gate packages `Reader.app` twice. `Data` and
`Omitted` both exist under `Contents/Resources` on the packaging host; only
one is passed via `--bundle-resource` per image. The client checks absolute
paths under `/Applications/Reader.app/Contents/Resources` and `/tmp`.

The guest requests mounted URLs with `NSURLVolumeNameKey` and
`NSVolumeEnumerationSkipHiddenVolumes`. It retains the result across a pool
drain, checks the file URLs for `/`, `/tmp` and `/Users/guest`, then asks
for unsupported file-reference URLs. Exits 7, 8 and 9 mean a wrong count,
wrong URL or unexpected file-reference result, respectively.

`getResourceValue:forKey:error:` must return `/`, `tmp` and `guest` for
those roots. Exits 31–32 mean a failed lookup or a wrong name after a pool
drain. Exit 33 means the selected file did not resolve to `/`. Exit 34
means the omitted sibling did not clear the output and report Cocoa error 260.

| Selected | Guest commands, in order | Expected exits |
| --- | --- | --- |
| `Data` | `darwinrun manager data`, `darwinrun manager omitted`, `darwinrun manager data` | 0, 2, 0 |
| `Omitted` | `darwinrun manager omitted`, `darwinrun manager data`, `darwinrun manager omitted` | 0, 2, 0 |

Only successful runs print `NSFileManager: PASS`. Exit 2 means the expected
selected file was absent or writable. The gate checks
the entire transcript from the first command through `halt` in each boot.

## Native macOS comparison

From the repo root, as a **non-root** account on Intel macOS or Apple silicon
with Rosetta, run the following in a shell. Nothing goes in `/Applications`.
The native filesystem has no packager selection step, so stage only the
selected sibling. Make both it and the directory read-only for the caller.

```sh
(
  set -eu
  umask 077
  client="$PWD/fixtures/darwin-file-manager/file-manager.macho"
  stage=$(mktemp -d)
  cd "$stage"
  trap 'chmod -R u+w "$stage"; rm -rf "$stage"' EXIT
  resources=Reader.app/Contents/Resources
  mkdir -p "$resources" tmp
  printf hello > "$resources/Data"
  chmod 0444 "$resources/Data"
  chmod 0555 "$resources"
  test ! -w "$resources/Data" && test ! -w "$resources" || exit 1
  "$client" data relative
  rc=0; "$client" omitted relative || rc=$?; test "$rc" -eq 2
  "$client" data relative
  chmod u+w "$resources"
  mv "$resources/Data" "$resources/Omitted"
  chmod 0555 "$resources"
  "$client" omitted relative
  rc=0; "$client" data relative || rc=$?; test "$rc" -eq 2
  "$client" omitted relative
)
```

Expect four `NSFileManager: PASS` lines, silent negative controls, and exit 0
from the shell block. A client exit of 1 identifies singleton identity; 2–6
identify the selected file, omitted sibling, bundle directory, absent path or
temporary directory, respectively. Exits 11–15 (0600) and 21–25 (0400)
identify a failed initial query, create, live query, unlink/disappearance or
close. Exit 30 means output failed; 64 means invalid arguments.

## Rebuild and inspect

From the repository root, using Clang and LLD 19.1.7 with the
[pinned SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-file-manager/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/file-manager-rebuilt"
llvm-nm-19 -um "$work/file-manager-rebuilt/file-manager.macho"
llvm-objdump-19 --macho --section=__TEXT,__objc_methname "$work/file-manager-rebuilt/file-manager.macho"
```

The script compares the rebuilt bytes with the fixture (SHA-256
`23ba8122ea16a73d956c7e0ef52c7deb45d861765b6ad3ca3aa08a5d6c9aed4c`). The
client binds `NSFileManager` from Foundation, Objective-C string constants
from CoreFoundation, `_objc_msgSend` from libobjc and POSIX calls from libSystem.
