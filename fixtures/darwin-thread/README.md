# NSThread identity and per-thread dictionaries

On macOS, run `./fixtures/darwin-thread/thread.macho check`. Expect
`NSThread: PASS` and exit 0. The client starts no threads. It checks that
`currentThread` and `mainThread` identify one stable main thread and that two
new, unstarted instances are distinct and not main. It retains and releases
all three. An executable-defined subclass checks the Foundation class and
metaclass bindings against Objective-C runtime lookup.

The client writes a previously absent key in the main thread’s dictionary
and reads it via `currentThread`. It writes a different value under the same
key on one unstarted thread, then checks both values and the key’s absence
on the other unstarted thread. It deliberately leaves the main value set.

**Space only:** `scripts/check-foreign-syscalls.sh` runs `check`, `detach`,
then `check` in one boot. After `NSThread: sending detach`, the guest must
exit 127, without the target printing `NSThread: callback invoked` or the
call returning (exit 90). The second `check` must find the main dictionary
key absent again. Do not use `detach` as a negative test on macOS: it asks
Foundation to start a real thread.

## Rebuild

From the repository root, with Clang/LLD 19.1.7 and the
[10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
bash fixtures/darwin-thread/rebuild.sh \
  .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk \
  .amp/in/orb-backup/nsthread-fixture/rebuilt
```

The script compares its result byte-for-byte with the included x86_64 PIE
(18,560 bytes; SHA-256 `5e5b5569635dbad0d349c89a5b8071e384ae9c798bd9b3d4361a5d1590e6be44`).
