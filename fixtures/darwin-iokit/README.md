# IOKit data queue consumer

Run `data-queue.macho` without arguments or stdin. When every check succeeds,
it writes `IODataQueue: PASS` followed by a newline to stdout and exits 0.
Failures print nothing; the exit code identifies the check:

| Exit | Failed check |
| --- | --- |
| 1 | Empty queue: no data available, null peek, underrun without copying or moving either cursor. |
| 2–3 | Peek and copy the first entry; find the second at byte offset 7. |
| 4 | A four-byte buffer cannot hold a five-byte entry: return `kIOReturnNoSpace`, report size 5 per the 10.12 header, leave every destination byte and both cursors unchanged. |
| 5 | Peek and retry that same entry with enough space. |
| 6 | Skip the third entry with a null destination; the queue must now be empty at offset 23. |
| 7–8 | Consume an entry ending exactly at capacity (32), then the entry at offset zero. |
| 9 | Wrap when only one byte remains for the next entry header. |
| 10 | Wrap when the size word fits at offset 25 but the payload would cross the end. |

[The client](data-queue.c) includes `<IOKit/IODataQueueClient.h>` and sets up
the SDK's `IODataQueueMemory` in guest-owned storage. It checks the address,
size and payload returned by peek, the copied bytes and surrounding guard
bytes on dequeue, and the head and tail after each operation. No producer,
device, notification port, concurrency or host IOKit runtime is involved.

## Rebuild and inspect

Use Clang/LLD 19.1.7 and the [sparse macOS 10.12 SDK checkout](../darwin-cli/README.md#rebuild-and-check)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repo root:

```bash
work=.amp/in/orb-backup/apple-cli
git -C "$work/apple-sdks" sparse-checkout add MacOSX10.12.sdk/System/Library/Frameworks/IOKit.framework
bash fixtures/darwin-iokit/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/iokit-build"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/iokit-build/data-queue.macho"
```

The script compares its output byte-for-byte with the included thin x86_64
Mach-O (12,872 bytes; SHA-256 `afaacd77a98cfac00cbc0a26e103406f00a960026693e16389b7cf4a52ddc082`).
Only IOKit (`_IODataQueueDataAvailable`, `_IODataQueuePeek`, `_IODataQueueDequeue`)
and libSystem (`_puts`, `dyld_stub_binder`) are imported.

## Default-queue worker

[worker-queue.c](worker-queue.c) uses a 32-byte ring in process memory. Main
submits one block to the default-priority global dispatch queue **before** it
writes any entry. It writes a four-byte payload and release-stores tail 8.
The worker acquire-loads that tail, checks availability and the peek address,
then dequeues and verifies the byte count, every payload byte, the new head
and the empty queue. It release-stores an acknowledgement. Main must acquire
that acknowledgement and see both cursors at 8 before publishing an eight-byte
payload. The same worker repeats the checks; both cursors must finish at 20.
There is no kernel IOKit object, device access or notification port.

Run `worker-queue.macho` without arguments or stdin, under an external timeout:
an inline block cannot see the first publication, and an unserviced queue cannot
acknowledge it. Success prints just `IODataQueue worker: PASS` followed by a
newline and exits 0. Exit 1 or 2 identifies the failed message; 3 means `puts`
failed.

Rebuild using the SDK and toolchain above, from the repository root:

```bash
fixture=fixtures/darwin-iokit
work=.amp/in/orb-backup/apple-cli
sdk="$work/apple-sdks/MacOSX10.12.sdk"
for build in first independent; do
  bash "$fixture/rebuild-worker-queue.sh" "$sdk" "$work/iokit-worker-$build"
  cmp "$work/iokit-worker-$build/worker-queue.macho" "$fixture/worker-queue.macho"
done
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$fixture/worker-queue.macho"
```

The thin x86_64 Mach-O is 13,240 bytes (SHA-256
`74af7a4c7db0cbe06dced049b502ccc0a05bb906fe80de628558e2eb0093307e`).
It imports the same three IOKit functions as `data-queue.macho`. Its remaining
imports bind to libSystem: `_dispatch_get_global_queue`, `_dispatch_async`,
`__NSConcreteGlobalBlock`, `_memcpy`, `_puts` and `dyld_stub_binder`.
