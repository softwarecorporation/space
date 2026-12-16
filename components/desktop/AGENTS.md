# Windowed SCI desktop

- Start with [the shell contract](../../docs/desktop-shells.md) and [command acceptance criteria](../../docs/plans/2026-10-19-command-desktop.md). `app-desktop.in` owns entry and routing, `desktop-wm.in` owns focus and geometry, and `desktop-chrome.in` draws shared controls. Keep per-app state in the app modules.
- Switch live only through Settings. Keep the tiled command bar and overview actions typed and use one confirmation path for keyboard and pointer. Ask the authorized service to act. Focusing a terminal is not launching a new session. Only offer browser launch when a working component exists.
- Build both image variants and run `python3 scripts/check-desktop-shells.py --image "$BUILD_DIR/standard.bin" --out-dir "$BUILD_DIR/screens"`. Inspect both shells and exercise focus, dismissal, switching and the actual app result. Windows inside a single SCI are not independent processes.
