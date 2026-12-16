# Framebuffer and SPDP

- `display.in` integrates the kernel-linked prototype; `display-standalone.in` is a separate build entry. Keep output scale, layout, launcher, seat and SPDP logic in their named modules. Preserve bounded damage, clipping and ownership checks. Keep this path as a regression baseline until the replacement passes equivalent interactions.
- Follow the [font source guide](../../assets/fonts/AGENTS.md) for generated tables. Check logical and physical coordinates, multiple typefaces and fallback with `scripts/check-display-output-text.py`.
- Exercise protocol denial as well as rendering with `scripts/check-spdp-protocol.sh` and the relevant `check-spdp-*.py` gate. Run the launcher and moving-window damage checks on a fresh kernel.
