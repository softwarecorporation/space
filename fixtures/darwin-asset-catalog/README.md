# Reading Spectacle 1.2's dialog image

`AssetProbe` is a distinct macOS SDK executable, not Spectacle. It opens
`/Applications/AssetProbe.app/Contents/Resources/Assets.car` in the Darwin guest,
seeks to determine its length and services positional reads with `lseek`/`read`.
There is no predecoded image in the binary. The input is the unchanged 269,032-byte
release catalog, not distributed here.

```sh
bash fixtures/darwin-asset-catalog/check-qemu.sh "$SDK" "$CAR" "$KERNEL_BIN" "$out" "$LIBSYSTEM_BIN"
```

Use the 10.12 SDK, Clang/LLVM/LLD 19, a source-built Space kernel, and its
`scripts/darwin-providers.sh` libSystem. `ZLIB_DIR` and `MBEDTLS_DIR` default to
the local pinned checkouts in `.amp/in/orb-backup`. The fixture statically
links the necessary inflate code from zlib `da607da739fa6047df13e66a2af6b8bec7c2a498`,
and hashes only in the probe using Mbed TLS `2fc8413bfcb51354c8e679141b17b3f1a5942561`.
Upstream license texts accompany the built bundle.

`$out/asset-serial.log` must report this SHA-256 of the 780×654×4 pixel bytes,
then the clipped composition check, then exit 0:

```
0ecbddee598341ae60a5d37d624346a4b55ac00c5e782fa01df7b3e7e58c1c9f
asset probe: clipped 8x3 BGRA source-over and stride guards ok
```

The native mutation check also selects a different name and the 2× rendition,
renames a facet, reverses the key format and tuples, removes the filename and
relocates the CTSI block. It rejects short reads, bad block extents, malformed
keys, wrong pixel format/stride/compression, bad gzip CRC and decoded size.

## Modal consumer

Include [`asset-catalog.h`](asset-catalog.h) for the service contract. For an
SDK Mach-O, `bash fixtures/darwin-asset-catalog/build-reader.sh "$SDK" "$out"`
builds `$out/libspacecar.a`. For a service, compile `services/darwin-asset-catalog.c`
with the pinned zlib header and bind `inflateInit2_`, `inflate`, `inflateEnd`.
Only the caller opens files and publishes pixels.

```c
SpaceCarFile file = {fd_context, read_at, catalog_size};
SpaceCarClip clip = {dst, available_bytes, stride_bytes, width, height, image_x, image_y};
int ok = space_car_decode(&file, asset_name, 1, scratch, space_car_compose_row, &clip);
```

`scratch` points to caller-owned `SpaceCarScratch` (64 KiB, not on the small
Darwin stack). The file must be stable and scratch and destination disjoint.
`read_at` must return the exact requested byte count; it need not map the file.
Use a custom row callback if positioning depends on the decoded dimensions.
The image origin is in destination pixels measured from the top left. The
sink composites premultiplied BGRA over opaque little-endian XRGB at 1:1 and
clips to the supplied destination. To also clip to a view rectangle, point
`dst` at its visible top-left pixel and make the image origin relative to it.
Never publish a partial decode: even a bad final gzip trailer returns 0.

The supported profile is BOMStore v1 single-leaf FACETKEYS and RENDITIONS,
KEYFORMAT v0, default rendition attributes plus the requested integer scale,
and CTSI v1 dense BGRA with one CELM type-2 gzip member. The reader checks only
the lookup/decode path, not every unrelated payload in the catalog. It bounds
directories to 128 names, trees to 512 entries, formats to 32 attributes,
dimensions to 2048×2048 and compressed payloads to 32 MiB. It does not handle
multi-level trees, vector assets, arbitrary format conversions or resampling.
This fixture tests composition into guest memory, not modal presentation or input.
