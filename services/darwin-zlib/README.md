# Darwin libz checksum provider

Build from the same [zlib v1.3.2 commit](https://github.com/madler/zlib/tree/da607da739fa6047df13e66a2af6b8bec7c2a498) as the XAR reader:

```sh
ZLIB_DIR=/src/zlib scripts/build-darwin-zlib.sh out/libz.bin
python3 services/darwin-zlib/check-image.py out/libz.bin
```

The build uses Git, tar, Clang and GNU binutils. It archives the pinned sources,
including the pregenerated `crc32.h` tables and the license embedded in the
image. No system headers, host libc or writable provider pages are needed.
The `SPDYLIB1` header and entry stubs occupy the first page of the 64 KiB RX
reservation at `0x5009e000`. The three entries tail-call upstream `zlibVersion`,
`crc32` and `adler32` using the Darwin x86-64 integer/pointer calling convention.
This is not the full compression library.

The optional check reads the raw export table and calls the built code from an
RX mapping on x86-64 Linux. It checks version, checksum initialization and
incremental updates, not Darwin loader behavior or Sparkle execution.
