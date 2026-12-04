# Darwin libz checksum probe

Run `checksums.macho` without arguments or resources. Success prints `zlib checksums ok`
and exits 0. The version string must be non-null and nonempty; no specific release is required.

The probe checks the 11 bytes `53 00 f1 2a 81 07 ff 09 a4 30 11` both in one
call and in two updates (4 bytes, then 7). The expected values are constants,
not computed with the library under test. They were calculated using reflected
CRC-32 polynomial `0xedb88320` with initial and final XOR `0xffffffff`, and
Adler-32 sums initialized to `(1, 0)` modulo 65521.

| Bytes processed | CRC-32 | Adler-32 |
| --- | --- | --- |
| 0 (initial value) | `00000000` | `00000001` |
| 4 | `2ee0667a` | `035c016f` |
| 11 | `8c6f19cb` | `189203e4` |

Exit codes: 1 for version, 2 for initialization, 3/4 for one-shot CRC/Adler,
5 for either prefix, 6/7 for incremental CRC/Adler, 8 for output failure.

## Rebuild and inspect

From the repo root, use Debian Clang/LLD 19.1.7 and the
[pinned macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check).

```bash
fixture=fixtures/darwin-zlib
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/zlib-rebuild
bash "$fixture/rebuild.sh" "$sdk" "$out"
cmp "$out/checksums.macho" "$fixture/checksums.macho"
llvm-objdump-19 --macho -p --dylibs-used --rebase --bind --weak-bind --lazy-bind "$out/checksums.macho"
```

SHA-256: `7c3b61bf9a62e29e83a891f9f18fb47fbc4dc2e16a79b3a0cf5d9991b217f9db`.
The thin x86_64 PIE executable has `LC_MAIN` and `LC_DYLD_INFO_ONLY`, four
lazy-pointer rebases, no chained fixups and no weak binds. Its only dependencies are:

| SDK install name | Ordinary bind | Lazy binds |
| --- | --- | --- |
| `/usr/lib/libz.1.dylib` | — | `_adler32`, `_crc32`, `_zlibVersion` |
| `/usr/lib/libSystem.B.dylib` | `dyld_stub_binder` | `_puts` |
