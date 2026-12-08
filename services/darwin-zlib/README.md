# Darwin libz provider

Build from the same [zlib v1.3.2 commit](https://github.com/madler/zlib/tree/da607da739fa6047df13e66a2af6b8bec7c2a498) as the XAR reader:

```sh
ZLIB_DIR=/src/zlib scripts/build-darwin-zlib.sh out/libz.bin
python3 services/darwin-zlib/check-image.py out/libz.bin
```

The build uses Git, tar, Clang and GNU binutils. It archives the pinned sources,
including the pregenerated `crc32.h` tables and the license embedded in the
image. No system headers, host libc or writable provider pages are needed.
The `SPDYLIB1` header and entry stubs occupy the first page of the 64 KiB RX
reservation at `0x5009e000`. It exports `zlibVersion`, `crc32`, `adler32`,
`inflateInit2_`, `inflate` and `inflateEnd`. Streams use the caller's allocator
or the mapped guest libSystem's `calloc` and `free`. AppKit's catalog reader
supplies its own bounded scratch arena. There is no host codec or encoder.

The optional check reads the raw export table and calls the built code from an
RX mapping on x86-64 Linux. It checks version, checksum initialization and
incremental updates, not Darwin loader behavior or Sparkle execution.
