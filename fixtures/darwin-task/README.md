# NSTask configuration and synchronous launch

On macOS, run `./fixtures/darwin-task/task.macho check`. Success prints
`NSTask: PASS` and exits 0 without starting a child. The client checks fresh
tasks for nil paths and arguments and standard handles on descriptors 0, 1
and 2. Two tasks then get different launch paths and snapshots of the same
mutable argument list, taken on either side of an edit.

The client also follows Sloth's `lsofArguments` path with name lookup off.
It takes a mutable copy of `-F`, `fpPcntuaTdDiR`, `+c0`, appends `-n` and
`-P` together, and assigns the result to the first task. Removing the first
element and appending the list to itself must produce eight entries in order
without changing either literal or either task's arguments.

One task retains a pipe’s reader and writer separately as its standard input
and output. After releasing the pipe, the client sends three binary bytes
through the retained handles. It sets standard output to nil, checks the
getter, and releases that task. A second pipe, assigned as the first task’s
standard error and the other task’s standard output, must still transfer its
own bytes. Replacing the remaining output five times exercises release of the
old pipes in Space, which allows four live pipes per activation. The last
pipe must also transfer bytes. No default stream is closed or redirected.

## Space-only modes

`darwinrun task null` exercises Sloth’s two `fileHandleWithNullDevice` calls
without launching a child. The client drops the initial handle references
explicitly in lieu of a pool drain, leaving the task to retain standard input
and standard error. **Do not run this mode on macOS.** It relies on Space’s
ownership rules and two null slots per activation. A third handle must be nil
and a third open must fail with `EMFILE`, while a pipe still transfers data.

The client checks POSIX EOF and full write counts, binary `writeData:` and
non-nil empty `readDataToEndOfFile`, then `EBADF` after close. A replacement
reuses the input descriptor. Closing the old handle again and releasing the
task must leave the replacement and pipe usable. Literal `/dev/null` opens
must enforce read-only and write-only access; `/dev/nullx` must fail with
`ENOENT`. Success prints `NSTask: null streams PASS` and exits 0.

`darwinrun task duplicate` assigns a pipe to standard output and duplicates
its writer with `F_DUPFD` and its reader with `F_DUPFD_CLOEXEC`. The client
checks that flags belong to each descriptor, slot 12 cannot be allocated
twice, and invalid minima fail. Releasing the task closes the originals.
The duplicate reader must report `EAGAIN` while its writer is live, deliver
all three queued bytes after the writer closes, then return EOF. This tests
ownership inside one activation, not inheritance by a child.

`darwinrun task launch` must print `NSTask: sending launch` and exit 127;
if `launch` returns, the client exits 90 instead. Do not use `launch` as a
negative test on macOS: it requests an actual launch of `/usr/bin/true`.

## Isolated helper

`check-child.py KERNEL PROVIDERS OUTPUT` boots a separate SDK-linked parent
twice. It calls the Space-only trap directly. The static child checks CPL3,
argv and fresh stack bytes, writes its argument to stdout and exits 37.
The parent checks register preservation, descriptor ownership, a denied
data-only copy, a malformed image and recovery after a child page fault.
Rebuild the parent with `rebuild-child.sh SDK OUTPUT`. Never run it on macOS.

The same check runs `task.macho child` against the same helper. With just a
resource grant the guest exits 127. With an execution grant the SDK client
calls `launch`, drains the pipe to EOF, compares `first` and checks
`terminationStatus` 37. Both the plain and XML providers use this path.
Run `child` only in Space with the packaged test bundle.

In Space only, `darwinrun Parent lsof` opens `/tmp/marker` and launches
the separately assembled `services/darwin-lsof.asm` with `--darwin-lsof`.
The parent compares every field through EOF against its own PID, path and
open files and requires status 0. The ordinary `child` helper checks that
the same metadata query fails with `EACCES` under `--bundle-helper`.

## Rebuild

From the repository root, using Clang/LLD 19.1.7 and the [10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
bash fixtures/darwin-task/rebuild.sh \
  .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk \
  .amp/in/orb-backup/task-null-fixture
```

The script compares the result byte-for-byte with `task.macho` (23,704 bytes;
SHA-256 `d367da0ba9c753440e8e6f3e71f680857985a50ef54cbb3d8b36709cecfe03b3`).
The x86_64 PIE binds `_OBJC_CLASS_$_NSTask` at Foundation ordinal 2.
