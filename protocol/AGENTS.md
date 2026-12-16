# Shared layouts

- Match `boot-image.in` to the packager and loader. Check `scripts/check-image-formats.sh` and `scripts/check-image-variants.sh`. Keep boot table entries distinct from individual SCI manifests.
- Change both sides of `display.in` and `input.in` together. Follow [SPDP ownership](../docs/compositor-client-split.md) and check frame widths, stale ownership and denied input with the protocol and seat harnesses. Keep the guest-facing C surface loan in `darwin-surface-loan.h` consistent with the provider.
