# Unlaunched NSTask

On macOS, run `./fixtures/darwin-task/task.macho check`. Success prints
`NSTask: PASS` and exits 0 without starting a child. The client checks fresh
tasks for nil paths and arguments and standard handles on descriptors 0, 1
and 2. Two tasks then get different launch paths and snapshots of the same
mutable argument list, taken on either side of an edit.

One task retains a pipe’s reader and writer separately as its standard input
and output. After releasing the pipe, the client sends three binary bytes
through the retained handles. It sets standard output to nil, checks the
getter, and releases that task. A second pipe, assigned as the first task’s
standard error and the other task’s standard output, must still transfer its
own bytes. Replacing the remaining output five times exercises release of the
old pipes in Space, which allows four live pipes per activation. The last
pipe must also transfer bytes. No default stream is closed or redirected.

**Space only:** `scripts/check-foreign-syscalls.sh` runs `darwinrun task check`,
`darwinrun task launch`, then `darwinrun task check` in one boot. The middle
command must print `NSTask: sending launch` and exit 127; if `launch` returns,
the client exits 90 instead. Both checks must exit 0. Do not use `launch` as a
negative test on macOS: it requests an actual launch of `/usr/bin/true`.

## Rebuild

From the repository root, using Clang/LLD 19.1.7 and the [10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
bash fixtures/darwin-task/rebuild.sh \
  .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk \
  .amp/in/orb-backup/nstask-fixture/rebuilt
```

The script compares the result byte-for-byte with `task.macho` (18,560 bytes;
SHA-256 `74ed2538c64860a91d3e3c6659f6ed37714451843ca8c39801d4148ba1992a1a`).
The x86_64 PIE binds `_OBJC_CLASS_$_NSTask` at Foundation ordinal 2.
