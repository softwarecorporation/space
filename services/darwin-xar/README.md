# Darwin XAR read provider

Build an x86-64 guest image with:

```sh
EXPAT_DIR=/src/libexpat ZLIB_DIR=/src/zlib MBEDTLS_DIR=/src/mbedtls \
  bash scripts/build-darwin-xar.sh out/xar.bin
```

CI needs Git, tar, x86-64 Linux development **headers**, Clang and GNU
binutils (`ld.bfd`, `objcopy`, `size`). Supply Git repositories containing:

| Input | Upstream | Release | Commit passed to `git archive` |
|---|---|---|---|
| `EXPAT_DIR` | [libexpat/libexpat](https://github.com/libexpat/libexpat) | `R_2_9_0` | `a76b1174c1ea52abb639a4c69d52b630a8a106a2` |
| `ZLIB_DIR` | [madler/zlib](https://github.com/madler/zlib) | `v1.3.2` | `da607da739fa6047df13e66a2af6b8bec7c2a498` |
| `MBEDTLS_DIR` | [Mbed-TLS/mbedtls](https://github.com/Mbed-TLS/mbedtls) | `mbedtls-2.28.10` | `2fc8413bfcb51354c8e679141b17b3f1a5942561` |

A shallow clone of each named tag suffices. No submodules, generated host
libraries, or network fetches at build or guest run time are required. The
linker binds only the selected parser, zlib inflater and SHA-1 sources; the
RX image carries their licenses (MIT, zlib and Mbed TLS under Apache-2.0).

The loader supplies up to 256 KiB RX at `0x5005e000` and exactly 2 MiB of
initially zero private RW/NX storage at `0x60452000`. Both limits and the
first-page export bounds are checked by the linker. The parser heap occupies
the private space after static reader storage. It does not share an allocator
with the application. Only the path returned to the caller by `xar_get_path`
uses the mapped libSystem `_malloc`, for release with the caller's `_free`.
`file_open`, `file_read`, `file_seek` and `file_close` resolve `_open`, `_read`,
`_lseek` and `_close` on that same loader-supplied read-only export page.

The public page exposes `_xar_open`, `_xar_close`, `_xar_iter_new`,
`_xar_iter_free`, `_xar_file_first`, `_xar_file_next`, `_xar_get_path` and
`_xar_prop_get`. There is no writer or extractor. SHA-1 checks archive
integrity, not authenticity. Expat has no parameter-entity or external DTD
support. There is no entropy service: its hash salt fallback uses the CPU
cycle counter, not a cryptographically strong seed.
