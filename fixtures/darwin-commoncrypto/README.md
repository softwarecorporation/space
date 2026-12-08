# CommonCrypto incremental SHA-1 SDK client

`sha1.macho` imports `CC_SHA1_Init`, `CC_SHA1_Update` and `CC_SHA1_Final`
through `/usr/lib/libSystem.B.dylib`. The macOS 10.12 SDK's `libSystem.B.tbd`
re-exports `/usr/lib/system/libcommonCrypto.dylib`. Neither the build nor the
positive guest case needs Security.framework.

The client interleaves two stack-allocated `CC_SHA1_CTX` values. After the
first context buffers 63 bytes, a zero-length update and a 130-byte update
complete three blocks and leave one byte buffered. While that context remains
live, the second hashes the 56-byte SHA-1 test string (two final padding
blocks), then is reinitialized to hash the empty input. Every call must return
1 and each digest must match all 20 expected bytes.

| Input (no terminator) | Expected SHA-1 |
| --- | --- |
| Bytes `00` through `c0` inclusive | `c7b4dbb98c78008fd53159174b7baadf250fa5a9` |
| `abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq` | `84983e441c3bd26ebaae4aa1f95129e5e54670f1` |
| Empty | `da39a3ee5e6b4b0d3255bfef95601890afd80709` |

The digests are constants, independently reproducible with Python `hashlib.sha1`
on `bytes(range(193))`, the ASCII string and `b''`, respectively.

## Rebuild and inspect

From the repository root, with Clang and LLD 19.1.7 and the
[pinned macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check):

```bash
fixture=fixtures/darwin-commoncrypto
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/commoncrypto-fixture/rebuild
bash "$fixture/rebuild.sh" "$sdk" "$out"
for name in sha1 wrong-ordinal; do
  cmp "$out/$name.macho" "$fixture/$name.macho"
  llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/$name.macho"
done
```

`wrong-ordinal.macho` links the same object with a test-only `.tbd` that
attributes **only** `_CC_SHA1_Init` to libobjc; the stub is not packaged in
the guest. The other two SHA-1 functions, `_puts` and `dyld_stub_binder`
still bind to libSystem.

## Guest gate

`scripts/check-foreign-syscalls.sh` first runs the normal client with only
boot record 21 (libSystem) and requires bind refusal before entry. With
`MBEDTLS_DIR` set, records 21 and 42 (CommonCrypto) must suffice for two
launches, each printing `CommonCrypto SHA-1: PASS` and exiting 0. With the
same records and libobjc (24), the wrong-ordinal client must still be refused
before entry: having the implementation present does not change the ordinal.

## Default-queue SHA-1 and zlib client

`dispatch-checksums.macho` links only libSystem and libz.1. Main hashes the
first 13 bytes of the 56-byte test string above before submitting the block.
The worker hashes `1234` and saves its CRC32 and Adler32 accumulators. It
signals main, which hashes 14 more bytes into its own SHA-1 context before
releasing the worker to process `56789`. Main finishes only after receiving
the worker's verdict. Each thread owns its stack context; only a C11 atomic
phase is shared. An inline or unserviced queue stalls at the handshake, so
run this fixture under a host timeout.

The worker checks these constants (ASCII input, no terminator):

| Input | SHA-1 | CRC32 | Adler32 |
| --- | --- | --- | --- |
| `1234` | not finalized | `9be3e0a3` | `01f800cb` |
| `123456789` | `f7c3bc1d808e04732adf679965ccc34ca7ae3441` | `cbf43926` | `091e01de` |

Both digests and all four checksums must match before main prints
[the expected line](dispatch-checksums.expected.txt) and returns 0.
Rebuild and compare with the SDK and toolchain specified above:

```bash
bash "$fixture/rebuild-dispatch-checksums.sh" "$sdk" "$out"
cmp "$out/dispatch-checksums.macho" "$fixture/dispatch-checksums.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/dispatch-checksums.macho"
```
