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
