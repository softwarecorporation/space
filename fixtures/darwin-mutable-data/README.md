# NSMutableData: append, borrow, and copy

`mutable-data.macho check` sends the three messages Sparkle uses to prepare a
writable buffer: `+[NSMutableData data]`, `-appendBytes:length:`, and
`-mutableBytes`. It checks the length and every byte through both NSData and
CFData. Changing the original source must not change the buffer; changing a
byte through `mutableBytes` must change both views. A second mutable data
object keeps a different four-byte value throughout.

The first buffer starts at four bytes, including a NUL. Thirty-two subsequent
17-byte appends grow it to 548 bytes, crossing 32, 64, 128, 256 and 512 bytes.
The client reacquires byte pointers after resizing and never tests their
addresses. At 38 bytes, it takes an immutable snapshot with `-copyWithZone:`.
It retains the snapshot with `CFRetain`, relinquishes the Objective-C copy
reference, and checks the snapshot after in-place mutation and further growth.
The two mutable objects also exercise retain and release across the bridge.

The `temp` mode tests the file operation separately. Like Sparkle's
`temporaryFilename`, it appends the template including its NUL terminator and
passes `mutableBytes` directly to `mkstemp`. Two `/tmp/delta.XXXXXX` inputs
must produce distinct names. The client writes different bytes, reads each
back on the returned descriptor, closes both, and reopens each name to check
its contents. After each unlink, opening that path must fail with `ENOENT`.
The client then calls `mkstemp` twice on `/tmp/delta-fixed`, which has no
trailing `X`. The second call must fail with `EEXIST` and leave the byte
written through the first descriptor intact.
Space's harness packages the client as `Mutable.app`; `mkstemp` inside that
bundle must fail with `EROFS`. The `no-rng` mode uses the writable `/tmp`
template but requires `mkstemp` to fail with `EIO` when RDRAND is unavailable.

## Expected results

| Mode | Standard output (each line ends in LF) | Exit |
| --- | --- | ---: |
| `check` | `NSMutableData: PASS` | 0 |
| `temp`, Space with RDRAND | `NSMutableData: mkstemp PASS` | 0 |
| `no-rng`, Space without RDRAND | `NSMutableData: mkstemp EIO` | 0 |
| `unsupported`, macOS | `NSMutableData: sending resetBytesInRange:` then `NSMutableData: resetBytesInRange: returned` | 90 |
| `unsupported`, Space | `NSMutableData: sending resetBytesInRange:` only | 127 |
| Missing, unknown, or extra arguments | None | 64 |

The unsupported probe writes its first marker directly to stdout before
sending `-resetBytesInRange:`. Its range covers the middle byte of a three-byte
buffer. Status 90 means the method returned and zeroed only that byte; 13
means it returned but produced different contents. Space should reject the
selector, not the payload or range.

## Reproduce the executable

Use Clang and LLD 19.1.7 with the [pinned macOS 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect).
From the repository root:

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/mutable-data/fixture/rebuild
bash fixtures/darwin-mutable-data/rebuild.sh "$sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/mutable-data.macho"
```

The script compares the x86_64 PIE byte-for-byte with `mutable-data.macho`
(18,224 bytes; SHA-256 `757847624c3a7f20d4af11a0a6b427c22ab62c2d7fae0fe900ab13682cab0ffd`).
The client binds `_OBJC_CLASS_$_NSMutableData` to CoreFoundation (ordinal 3),
not Foundation (ordinal 2), and `_mkstemp` to libSystem. It links no Space code.
