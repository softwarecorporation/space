# NSPipe endpoints and descriptor reuse

Run `pipe.macho check` with no resource files or input. Success prints exactly
`NSPipe: PASS\n` to stdout and exits 0. Missing, extra or unknown arguments
exit 64 without printing. Here `\n` denotes one LF byte.

`pipe.macho live` keeps the writer open without sending bytes. Space refuses
the nonblocking read with exit 127. The QEMU check runs `check` before and
after this refusal to verify cleanup. Do not run `live` on a blocking pipe.

`graphical.macho` links AppKit to select the split instance arena and graphical
heap without requesting a window. It runs the same checks plus `full`, a
Space-only boundary test. A 4,097-byte `NSData` must fail. A 4,096-byte
payload ending in LF must survive a full pipe, EOF, UTF-8 conversion and pool
drain. QEMU repeats `full` after the refused live read.

The client creates two pipes with `+[NSPipe pipe]`, checks that each returns
the same endpoint objects on repeated lookups, and requires all four live
descriptors to differ. It sends `writeData:` with `61 00 ff 62` on the first
pipe and `be 00 ef` on the second. A POSIX `read` on the second reader must
return `be` first, even though the first pipe was written first. Closing the
first writer must leave all four bytes readable by `readDataToEndOfFile`.
The next call returns a non-nil empty `NSData`. Closing the reader must make
a read on its saved descriptor fail with `EBADF`.

With the second pipe still live, the third must reuse the first pipe's two
descriptor numbers, in either order. Repeating `closeFile` on the first pair
of handles must not close the replacement endpoints. The third pipe must
transfer its payload, and the second must still deliver `00 ef` through
`readDataToEndOfFile`. The retained first result must still contain its
original bytes after reuse. This check assumes no other code opens
descriptors between closing the first pipe and creating the third.

The client also uses Sloth's `[[NSString alloc] initWithData:encoding:]`
with `NSUTF8StringEncoding` on `readDataToEndOfFile` results. Both `61 00 ff 62`
and `00 ef` must return `nil`: the embedded NUL must not hide an invalid byte
or a truncated sequence. Fresh pipes supply `A\0猫🚀` (nine UTF-8 bytes, five
UTF-16 units), `ef bb bf 4f 4b` (a leading BOM followed by `OK`) and empty
input. After draining the data objects' autorelease pool, the client checks
`length`, `lengthOfBytesUsingEncoding:` and the full `UTF8String` buffer,
including its terminator. The BOM must be absent and empty input must yield
a non-nil empty string.

## Rebuild and inspect

From the repository root, with Clang/LLD 19.1.7 and the [pinned macOS 10.12
SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/pipe-foundation/fixture/rebuilt
bash fixtures/darwin-pipe-foundation/rebuild.sh "$sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/pipe.macho"
```

The script compares the linked x86_64 PIE byte-for-byte against `pipe.macho`
(18,304 bytes, SHA-256 `2e9bf3de63b38e5127d0c8bb009caf284706b90592ee9a3f93ac94afa06e2c80`).
It also compares `graphical.macho` (18,296 bytes, SHA-256
`4d85386a511d2b81999795181b9a6152dd51426ebbb668bfb976aa770cebc5ae`).
The table below describes `pipe.macho`; the graphical build inserts AppKit
before libSystem without importing any AppKit symbols.
The binary imports neither POSIX `pipe` nor `close`: their effects must come
from the Foundation messages.

| Ordinal | Dylib | Imported symbols |
| --- | --- | --- |
| 1 | libobjc | `_objc_msgSend`, `_objc_autoreleasePoolPush`, `_objc_autoreleasePoolPop` |
| 2 | Foundation | `_OBJC_CLASS_$_NSPipe`, `_OBJC_CLASS_$_NSString` |
| 3 | CoreFoundation | `_OBJC_CLASS_$_NSData` |
| 4 | libSystem | `dyld_stub_binder`, `___error`, `_fcntl`, `_memcmp`, `_puts`, `_read`, `_strcmp` |
