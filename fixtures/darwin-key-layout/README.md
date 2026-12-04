# Display a key from caller-supplied layout data

[Spectacle's shortcut translator](https://github.com/eczarny/spectacle/blob/eacf5bb6499257c83e03f51660f38106af8ee914/Spectacle/Sources/SpectacleShortcutTranslations.m#L45-L85)
passes a `UCKeyboardLayout` from a TIS input source to `UCKeyTranslate`. It asks
for the display action, with no modifiers, `LMGetKbdType()`, initial state zero
and room for four UTF-16 units. Its option is `kUCKeyTranslateNoDeadKeysBit`
(the **bit number**, zero), not the mask (one).

This [SDK client](key-layout.c) supplies its own layout bytes and keyboard type.
It does not fetch a layout, listen to the keyboard, use LaunchServices, or run
Spectacle. Success prints `Key layout: PASS` plus LF and exits 0. Failure exits
silently with the number of the assertion group. The two keyboard headers have
different modifier maps and table indices. The checks distinguish range ends
from adjacent nonmatching types, selected from default modifier mappings, no
character from U+0000, and sequence indices from literal code units. Sentinels
check the unused output slots, including on short-buffer and unsupported calls.

## Guest provider contract

The [provider](../../services/darwin-coreservices.c) is one RX `SPDYLIB1` page
at `0x5000b000`. It exports only `_UCKeyTranslate` and requires no private RW
page, IPC, syscalls or privileged pointers. The client owns all storage.

- Supports `kUCKeyActionDisplay`, options 0 or 1, and a non-null, zero initial
  dead-key state. First matching non-default keyboard range wins (inclusive);
  otherwise header zero supplies the tables. An out-of-range modifier uses the
  selected keyboard's `defaultTableNum`.
- Returns one literal `UniChar`, or zero units for `0xfffe` and `0xffff`.
  As specified by the SDK's `UnicodeUtilities.h`, `10` in bits 15–14 means a
  literal if the sequence index is absent or the referenced entry does not
  exist. An actual indexed sequence or a state-record output is unsupported:
  `paramErr`, zero length, no output or state change. This refusal is a Space
  limit, not expected behavior on macOS. Zero capacity for a literal returns
  `kUCOutputBufferTooSmall`; lengths count UTF-16 units, not bytes.
- This is a lookup on an **already readable, native-endian x86_64 guest
  resource**, not a validator for an untrusted file. `UCKeyTranslate` takes
  no total blob length. The provider checks format tags on accessed tables,
  32-bit offset extents and address arithmetic, the selected table and key
  indices, and caps the linear scan at 256 keyboard headers. It cannot detect
  every truncated blob or verify that an offset lands in its allocation.
  The caller must supply readable storage for all referenced tables and valid,
  nonoverlapping state, length, and output storage. An inaccessible address can
  fault the guest; passing it does not grant privileges. No state records,
  terminators, feature metadata, or sequence payloads are read.

## Rebuild and inspect

Use Clang/LLD 19.1.7 and the [macOS 10.12 SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repo root:

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-key-layout/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/key-layout"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/key-layout/key-layout.macho"
```

The script compares the result byte-for-byte with `key-layout.macho` (12,704
bytes; SHA-256 `2b7414951acf816db69fb38c961487d9b05c68493147d370112e38fb16f1045d`).
The client binds `_UCKeyTranslate` to the CoreServices umbrella (ordinal 1)
and `_puts` and `dyld_stub_binder` to libSystem (ordinal 2). It uses the SDK
compiler's default protections; each test resets all four slots of its static
output buffer. No SDK library, header, or keyboard layout is bundled.

Build the provider separately with the freestanding x86_64 C ABI and GNU ld:

```bash
clang -target x86_64-linux-gnu -fuse-ld=bfd -std=c11 -Os -Wall -Wextra -Werror \
  -ffreestanding -fno-pic -mno-red-zone -nostdlib -static \
  -Wl,--build-id=none,--defsym,provider_base=0x5000b000,-T,services/darwin-provider.ld \
  services/darwin-coreservices.S services/darwin-coreservices.c -o "$work/key-layout/coreservices.bin"
```
