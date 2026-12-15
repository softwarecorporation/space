# Space Desktop Shells (SCI v2)

Space's graphical desktop environment (`components/app-desktop.in`, boot kind `49`,
linked at `0x6C000000`) runs as an isolated **SCI v2 dynamic component** under the
APP-API v1 contract rather than accumulating inside `kernel/kernel-root.in`.

Plain `desktop` keeps the kernel-linked Classic compositor (`components/display.in`)
as the regression baseline. When `app-desktop.sci` is packed into `standard.bin`,
`desktop <mode>` and `runapp desktop [mode]` launch the SCI v2 desktop shell.

## Desktop Options

- **GNOME Shell (`desktop gnome`)**: Nearly 1:1 GNOME 47 / Libadwaita Dark UX.
  - 32 px pure-black top bar with dynamic Activities workspace pills (4 workspaces),
    centered live CMOS RTC date/time, and system status cluster.
  - Layered Adwaita Dark wallpaper and 38 px Libadwaita window headerbars with
    circular minimize/maximize/close buttons and perimeter drop shadows.
  - Full **Activities Overview** (`Tab` / `F1` / Activities pill) with live search
    across applications, SparkFS files, and inline math evaluation, scaled window
    preview cards, adjacent workspace peeks, floating bottom Dash with running-app
    indicators, and a 3x3 Show Apps grid.
  - **Date & Notifications Calendar Popover** and **Quick Settings Popover** with
    live shell switching, layout toggling, accent color cycling, and wallpaper cycling.
- **Alpenglowed (`desktop alpenglowed` / `desktop alpenglowed-tiled`)**:
  Inspired by `softwarecorporation/alpenglowed` (used strictly as a design reference).
  - Obsidian `#161619` canvas with top floating status pills (`ALPENGLOW`, `UTC`,
    `UP`, `MEM`, `WIN`, plus interactive `TILED`/`FLOAT`, `GNOME`, and `BAR` pills).
  - Centered `750x475` command bar (`#161618`, `#2C2C31` border, `#F8BD38` amber
    accent) supporting app search, live inline arithmetic evaluation, inline shell
    (`> cmd`), SparkFS file search (`/query`), and a 52 px bottom keycap action bar.
  - 2-column tiled (default) or floating window stage with amber focus border.

Switch live between GNOME and Alpenglowed at any time using `F6`, GNOME Quick
Settings, Settings -> Desktop Environment, Alpenglowed's `GNOME` top pill, or
`shell gnome` / `shell alpenglowed` inside Terminal.

## Native App Surface

### Windowed Apps Inside `app-desktop.sci`

1. **Terminal**: interactive command shell (`ls`, `cat`, `write`, `rm`, `calc`,
   `mem`, `uptime`, `date`, `shell gnome|alpenglowed`, `tile`, `float`, `open`).
2. **Files**: split-view SparkFS browser with live directory listing, file preview,
   `+ New File`, and `Delete Selected`.
3. **Text Editor**: multi-line editor backed by SparkFS `/notes.txt` (`Ctrl+S` / `Save`).
4. **Calculator**: interactive 4x5 keypad + keyboard shunting-yard evaluator + history.
5. **System Monitor**: live tick sparkline, real `mem-heap-free()` card, uptime,
   and active workspace components list.
6. **Settings**: live GNOME / Alpenglowed switcher, 5 accent colors, Floating vs
   Auto-Tile layout, keyboard shortcuts, and About Space.
7. **Clocks**: live CMOS RTC clock and interactive stopwatch.

### Isolated CLI / Filesystem SCI v2 Apps (`runapp <app>`)

`calc`, `notes`, `hd`, `sysmon`, `bench`, `files`, `clock`, `sum`, `man`, `sysinfo`,
`grep`, `wc`, `tree`, `diff`, and `desktop`.

## Module Ownership

- `components/desktop-chrome.in`: direct BGA/PCI framebuffer primitives, rounded
  rectangles, perimeter shadows, Space UI Sans/Mono typography, geometric app icons,
  CMOS RTC clock/calendar math, and integer expression engine.
- `components/desktop-wm.in`: window geometry, Z-order, focus, 4 workspaces, and
  2-column tiling layout policy.
- `components/desktop-apps.in`: the 7 interactive windowed applications.
- `components/desktop-gnome.in`: GNOME Shell chrome, Overview, Dash, and popovers.
- `components/desktop-alpenglowed.in`: Alpenglowed status pills, command bar, and
  tiled stage.
- `components/app-desktop.in`: SCI v2 entry, kernel/APP-API v1 dynamic imports,
  direct PS/2 mouse/keyboard + USB HID + serial control loop, and live mode switcher.

## Verification

```bash
bash scripts/build-images.sh
python3 scripts/check-desktop-shells.py \
  --image /tmp/space-images/standard.bin \
  --out-dir /tmp/space-desktop-shells
```

## Runtime Scope Note

`app-desktop.sci` runs as an isolated SCI v2 dynamic module in a CPL0 identity-clone
domain (the same execution model as other `runapp` apps documented in `architecture.md`).
It binds kernel framebuffer/typography/SparkFS exports by name through the SCI v2
dynamic linker at load time.
