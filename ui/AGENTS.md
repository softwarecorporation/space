# Crepuscularity views

- Put app templates in [apps](apps/) by app, launcher templates in [shell/launcher](shell/launcher/) and reusable controls in [shared](shared/). Keep live stems unique: they name the generated files and `VIEW-` constants.
- Author presentation in `.crepus`. The [shared driver](../components/crepus-view.in) reads native View IR directly. Extend supported nodes there instead of generating per-screen drawing code. Keep state, focus and authorized actions in the owning `.in` component.
- Register live templates in [the packager](../scripts/crepus_view.py). With the [CI-pinned CLI](../.github/workflows/ci.yml) on `PATH`, run `python3 scripts/crepus_view.py` and `python3 scripts/crepus_view.py --check`. Commit template and generated data together.
- Exercise the affected [Classic](../components/display/AGENTS.md) or [SCI](../components/desktop/AGENTS.md) interaction in QEMU. A host preview cannot verify live bindings or action routing.

## Preview fixture

- Treat the reactive values in [preview/desktop.crepus](preview/desktop.crepus) as sample state. Editing the scene does not change runtime focus, storage or editor behavior.
- With `crepus` on `PATH`, run `bash scripts/check-crepus-desktop.sh` from the repo root. Inspect the 1280×800 snapshot at `${BUILD_DIR:-/tmp/space-crepus-desktop}/desktop.ppm` for clipping and alignment.
