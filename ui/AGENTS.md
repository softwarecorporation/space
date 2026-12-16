# Crepus desktop fixture

- Treat the reactive values in `desktop.crepus` as sample state. Editing the scene does not change runtime focus, storage or editor behavior.
- With `crepus` on `PATH`, run `bash scripts/check-crepus-desktop.sh` from the repo root. Inspect the 1280×800 snapshot at `${BUILD_DIR:-/tmp/space-crepus-desktop}/desktop.ppm` for clipping and alignment.
