# CFUUID creation and byte access

`uuid.macho` is a cross-build of the accompanying `uuid.c`, not an Apple
executable. Its only dylib dependencies are CoreFoundation and libSystem.
The three UUID imports are `CFUUIDCreate`, `CFUUIDGetUUIDBytes` (a 16-byte
struct returned by value), and `CFUUIDGetTypeID`. No SDK files are distributed.

The `uuid` gate in `scripts/check-foreign-syscalls.sh` launches the client
twice with RDRAND enabled. It checks Space's non-default allocator refusal,
two distinct live UUIDs, their type IDs, the v4 version and RFC variant bits,
and all 16 bytes after a retain/release and 128 temporary UUID allocations.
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

The rebuild compares the 13,160-byte x86_64 PIE byte-for-byte with the fixture
(SHA-256 `ca54ca8808afa558cc45cedb8a83af46add05d513d73d22c54fee259ccc2e340`).
