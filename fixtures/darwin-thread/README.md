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

## GCD2 worker identity

`+mainThread` always returns the object owned by the main launch slot, even if
the worker requests it first. With a `GCD2` libSystem, Foundation identifies
the caller by the address returned by `___error`, without reading or writing
errno: `0x6000fffc` denotes main and `0x61010000` denotes the worker. A
missing selector or any other address is refused. An older libSystem needs
neither the selector nor a worker page and keeps the original main-only behavior.

The worker object lives in the normal object arena. Foundation keeps the
owning pointer at offset `0xff0` of the existing GCD2 queue page, before the
unwind catch head at `0xff8`. Both slots reset with the activation. Publication
of a thread or its dictionary chooses one fully constructed object; if both
callers constructed one, the loser releases its own candidate. No Objective-C
callback runs with the arena locked. Each thread can mutate its own dictionary;
this does not make concurrent mutation of the *same* dictionary safe.

To test the worker without admitting Foundation to a mixed-provider dispatch
queue, run the built `foundation.bin` on Linux x86_64:

```sh
dir=fixtures/darwin-thread
out=.amp/in/orb-backup/foundation-worker/check
mkdir -p "$out"
source scripts/darwin-providers.sh
build_darwin_providers "$out"
clang -no-pie -fno-pie -pthread -O2 -Wall -Wextra -Werror \
  "$dir/check-worker.c" "$dir/worker-abi.S" \
  -Wl,--section-start=.test_system=0x50000000,--section-start=.test_objc=0x50003000 \
  -o "$out/check-worker"
timeout 15 "$out/check-worker" "$out/foundation.bin"
timeout 15 "$out/check-worker" "$out/foundation.bin" legacy
```

The [two-pthread driver](check-worker.c) invokes the built Foundation method
implementations. Its [adapters](worker-abi.S) supply errno identity, allocation
and message callbacks, not NSThread identity or dictionaries. First the worker
requests main before main has run. After a reset both threads pause inside
`+alloc` for the same main object and again for its dictionary. Both must see
the winning objects, and both unused candidates must be released. Each thread
writes a different value under the same key and reads its own value back.
The driver also checks an unmarked libSystem without a worker mapping and
refusal of missing or invalid GCD2 identity. It does not run an app or enable
Foundation worker admission. The unchanged SDK binary above remains the QEMU
check of the actual single-thread dispatch path and launch cleanup.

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
