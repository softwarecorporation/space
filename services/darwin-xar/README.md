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

Two archives can remain open in one activation; a third open returns NULL.
Parsing uses one shared scratch area, but each archive owns its file table,
subdocuments and borrowed strings until close. Closing an archive detaches
only its iterators; the caller still frees each iterator. The `XAR1` provider
supports these operations on main and on a dispatch worker without expanding
the private mapping.

The public page exposes `_xar_open`, `_xar_close`, `_xar_iter_new`,
`_xar_iter_free`, `_xar_file_first`, `_xar_file_next`, `_xar_get_path`,
`_xar_prop_get`, `_xar_subdoc_first`, `_xar_subdoc_next`, `_xar_subdoc_name`
and `_xar_subdoc_prop_get`. `_xar_extract_tofile` writes an entry of at most
4,096 bytes to a caller-supplied guest path. Each archive retains its checked
payloads in the existing private mapping; extraction needs no source descriptor
and grants no write access. There is no archive writer or signature API.
SHA-1 checks archive integrity, not authenticity. Expat refuses DTDs. There
is no entropy service: its hash salt fallback uses the CPU cycle counter,
not a cryptographically strong seed.

## Subdocument read contract

[Apple's writer](https://github.com/apple-oss-distributions/xar/blob/3efbc308e3699a4ab8258fd769f5853bae91a2dc/xar/lib/archive.c#L1686-L1695)
places named subdocuments directly under `<xar>`, before `<toc>`. The
[wrapper](https://github.com/apple-oss-distributions/xar/blob/3efbc308e3699a4ab8258fd769f5853bae91a2dc/xar/lib/subdoc.c#L160-L171)
is `<subdoc subdoc_name="…">`. This provider accepts flat, unqualified XML
property elements, for example `<major-version>2</major-version>` directly
inside that wrapper. It refuses duplicate subdocument names, empty names,
duplicate property keys within one subdocument, additional attributes,
nested properties, and non-whitespace text outside property elements. Scalar
values may contain escaped text, not embedded markup. These are metadata
lookups used by [Sparkle 1.15.1](https://github.com/sparkle-project/Sparkle/blob/945968a0ef19fb9ea87a0864468a67890ee233d7/Sparkle/SUBinaryDeltaApply.m#L47-L82);
reading them does not apply an update or verify a tree hash.

- **Limits per activation:** one open archive, 32 flat files, eight file
  iterators, eight subdocuments and 16 keys per subdocument. Names, keys,
  property text and existing TOC/file strings share a 32,768-byte pool;
  32,766 bytes are usable, including string terminators. Exceeding any
  archive limit refuses the open rather than truncating a result. Compressed
  and inflated TOCs and individual payloads remain limited to 65,536 bytes
  each.
- **Order and lifetime:** `first` and `next` return borrowed handles in
  reverse XML order, matching [libxar's head insertion](https://github.com/apple-oss-distributions/xar/blob/3efbc308e3699a4ab8258fd769f5853bae91a2dc/xar/lib/subdoc.c#L46-L92).
  No iterator is allocated. An empty list or the end of a list returns NULL.
  Names and property values are archive-owned UTF-8 strings: do not free
  them or use them (or the handles) after `xar_close`.
- **Lookup:** as in [libxar](https://github.com/apple-oss-distributions/xar/blob/3efbc308e3699a4ab8258fd769f5853bae91a2dc/xar/lib/filetree.c#L649-L670),
  a present key returns `0`; a missing key returns `-1` and clears `*out`.
  An empty or whitespace-only property is present but has a NULL value.
  Passing NULL for `out` tests existence alone.
