# CFUUID creation, byte access and string conversion

`uuid.macho` is a cross-build of the accompanying `uuid.c`, not an Apple
executable. Its only dylib dependencies are CoreFoundation and libSystem.
The UUID imports are `CFUUIDCreate`, `CFUUIDGetUUIDBytes` (a 16-byte struct
returned by value), `CFUUIDGetTypeID`, and `CFUUIDCreateString`. No SDK files
are distributed.

The `uuid` gate in `scripts/check-foreign-syscalls.sh` launches the client
twice with RDRAND enabled. It checks Space's non-default allocator refusal,
two distinct live UUIDs, their type IDs, the v4 version and RFC variant bits,
and all 16 bytes after a retain/release and 128 temporary UUID allocations.
It checks a retained string after releasing the source UUID and filling all
64 shared slots. Borrowed and copied ASCII and UTF-8 must match the original
bytes in uppercase `8-4-4-4-12` form. A 36-byte copy buffer must fail; 37
bytes must fit the text and its terminator. Conversion must refuse a
non-default allocator or a full pool. Releasing the retained string must
make room for exactly one new string.

On a separate boot without RDRAND, `darwinrun uuid n` requires 65 consecutive
NULL results and then creates, reads and releases a one-byte CFData in the same
guest. Each invocation must print its success line and exit zero.

## Rebuild and inspect

Use Debian Clang/LLD 19.1.7 and the [macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check)
at `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. Include CoreFoundation in
the SDK's sparse checkout. From the Space repository root:

```sh
work=.amp/in/orb-backup/apple-cli
git -C "$work/apple-sdks" sparse-checkout add MacOSX10.12.sdk/System/Library/Frameworks/CoreFoundation.framework
bash fixtures/darwin-uuid/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/uuid-rebuild"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/uuid-rebuild/uuid.macho"
```

The rebuild compares the 13,528-byte x86_64 PIE byte-for-byte with the fixture
(SHA-256 `2a8ac02245384b8484f2e469bf077ef719a5b37082871327621904b46146e76a`).
