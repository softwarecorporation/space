# SpaciousFS and storage

- Start with `fs2-layout.in` for disk format, `fs2-*` for file operations and `vfs.in` for descriptor semantics. Keep `nvme-unavailable.in` usable in the minimal image.
- Preserve unknown media on discovery and read failure. Use disposable disks for format and remount checks. Run `scripts/check-spaciousfs-init.sh`, `scripts/check-spaciousfs-ops.sh` and the affected volume harness. Verify shared offsets with `scripts/check-vfs-shared-offset.py`.
