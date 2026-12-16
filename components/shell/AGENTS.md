# Boot prompt and diagnostics

- Keep shared command behavior in `shell-common.in`. Check `shell-minimal.in` before using a standard-only service. The desktop's windowed Terminal has its own implementation.
- Exercise the real prompt with `scripts/check-qemu-shell.sh` and `scripts/check-shell-redir.sh`. For a new diagnostic, test the failure result as well as the success marker.
