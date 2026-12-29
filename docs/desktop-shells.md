# Space Desktop Shells (SCI v2)

Space's graphical desktop environment (`components/desktop/app-desktop.in`, boot kind `49`,
linked at `0x6C000000`) runs as one **SCI v2 dynamic component** under the
APP-API v1 contract. Its 13 built-in apps share a process and event loop.

Plain `desktop` keeps the kernel-linked Classic compositor (`components/display/display.in`)
as the regression baseline. When `app-desktop.sci` is packed into `standard.bin`,
`desktop <mode>` and `runapp desktop [mode]` launch the SCI v2 desktop shell.

## Desktop Options

- **Orbit shell (`desktop orbit`)**:
  - Four fixed workspace marks on the left and system controls on the right.
  - Graphite wallpaper and 38 px window headers with flat minimize, maximize
    and close controls.
  - **Activities Overview** (`Tab` / `F1` / workspace marks) with keyboard
    (`Up`/`Down`/`Enter`) and pointer search across applications, SpaciousFS files,
    and inline math evaluation (with `No results found` empty state), scaled window
    preview cards with click-to-focus/restore (including minimized windows) and
    close (`x`) buttons, adjacent workspace peeks, a 13-app floating bottom Dash
    with running-app indicators and hover tooltips, and a five-column Show Apps grid.
  - **Calendar and session counts** and **Quick Settings** with
    layout toggling, accent tone cycling, and appearance presets.
- **Alpenglowed (`desktop alpenglowed` / `desktop alpenglowed-tiled`)**:
  Inspired by `softwarecorporation/alpenglowed` (used strictly as a design reference).
  - Click a number on the left to switch workspaces. An underline marks the
    active workspace. On the right, click the layout to toggle tiling or
    **Search** / **Dismiss** to open or close the launcher.
  - Centered `750x475` command bar with a flat selection highlight,
    supporting 8-row scrolling across apps/actions and SpaciousFS `/query`
    search, live inline arithmetic evaluation, inline shell (`> cmd`, showing `Run`
    in the action bar), empty-results feedback, and a `<selected> of <total>` footer.
  - 2-column tiled (default) or floating window stage with an accent focus border and
    tiled retiling when restoring minimized windows.

Both shells center the RTC date and time on the display in a 32 px top bar.
Each window has a 32 px header with controls and room to drag. Press Esc
while dragging a floating window to restore its original position. The editor
puts document tabs there. Other apps show their icon. The border marks focus,
and app names remain available in search and the overview.
Frosted surfaces sample the backdrop four times per four pixels and add 1/16
of the average luminance to the dark tint. For memory, open System Monitor:
**Kernel heap free** measures unallocated kernel heap, not desktop memory use.

The [guest compositor](../components/desktop/desktop-motion.in) advances
transitions on timer ticks. Orbit's popovers and Alpenglowed's command bar
reuse a 1,488,000-byte backdrop pool. The top bar saves one color per group
of four pixels so repeated frames never tint the previous frame's labels.
If the desktop heap cannot fit the snapshots, controls switch immediately.
`anim=0` marks a settled frame. `appdraw=0` means the compositor skipped the
window pass; it does not measure GPU activity or count client calls.

Switch live only in **Settings → Desktop Shell**. Choose Orbit or Alpenglowed
without closing your windows. Choosing the current desktop leaves your layout
alone. Switching back to Alpenglowed opens the command bar with an empty search.
At launch, use `desktop orbit` or `desktop alpenglowed`.

Embedding hosts that draw their own cursor can launch `desktop orbit host-pointer`.
This skips only cursor drawing for the session. The guest still handles PS/2
input, hover, dragging and timed updates.

Both shells consume a single ordered queue of tagged PS/2 bytes. The device
driver captures up to 16 bytes per interrupt, independent of wallpaper or
window painting. The desktop dispatches at most 64 bytes per input pass so
USB, serial and frame presentation still progress under sustained input.
If the controller discards a modifier release before a read, the modifier can
remain active until the user presses and releases it again.

For fast keyboard input in QEMU, add `-device virtio-keyboard-pci` to the
standard image launch. Both shells use the device during the desktop session
and release it on exit. This bypasses QEMU's 16-byte PS/2 keyboard queue.
The VirtIO queue holds 64 events, including synchronization records. A burst
larger than the available slots can still lose events. PS/2 mouse input and
the serial console remain available.

In **Settings → Appearance**, select Graphite (folded planes), Lunar (a moon
and star field) or Dusk (a mountain sunset). Each preset sets the wallpaper,
app and terminal backgrounds and an accent tone. Choose sky blue, lilac, mint, apricot or rose
below the presets to adjust the accent alone. Orbit's Quick Settings cycles
through the same presets. The choice lasts for the desktop session, including
switches between shells.

## Native App Surface

### Windowed Apps Inside `app-desktop.sci`

1. **Terminal**: `fetch` shows the active desktop, resolution and kernel heap.
   Use `ls`, `pwd`, `cat`, `wc`, `vro`, `write`, `rm`, `echo`, `uname`, `calc`,
   `mem`, `uptime`, `date`, `tile`, `float`, `clear` or `open`. Press Ctrl+Q
   to leave the desktop for the guest shell. Save drafts first.
2. **Files**: click once to select. Double-click or press Enter to edit text
   under 16 KiB. Use Read or Ctrl+R for a preview. Binary files open in Hex
   Inspector. New File opens a named draft. Ctrl+S creates the file on SpaciousFS.
   When rows extend beyond the tile, the path
   bar shows the visible range (for example, `2-4 of 4`). Use Up and Down to scroll.
3. **Text Editor**: start in `/notes.txt`, edit a file from Files or type
   `vro filename` in Terminal. Ctrl+F searches as you type. The arrow keys
   cycle through matches. Enter keeps the new position and Esc restores the old one.
   Click a tab or use Ctrl+N and Ctrl+P to switch documents. Each tab
   keeps its edits, caret and scroll position. An asterisk marks unsaved edits.
   Press Ctrl+S or click its keycaps to save the active file to SpaciousFS.
   The keycaps disappear after a successful save. In Files and the editor,
   hovering highlights the whole shortcut. Holding Ctrl highlights just that
   key in the focused window.
   Click to place the caret or use arrows, Home and End. Backspace and Delete
   remove one decoded character or join lines. The numbered viewport follows
   the caret in both axes. The status bar shows line, column, words and bytes.
   Empty files stay empty. Binary files and files of 16 KiB or more open
   read-only so saving cannot replace the original with a preview.
   If the saved file changes, the editor keeps the draft and shows “File changed”.
   Minimize to retain drafts. Closing the window discards them and resets the tabs.
4. **Calculator**: interactive 4x5 keypad + keyboard shunting-yard evaluator + history.
5. **System Monitor**: guest uptime, free kernel heap, completed desktop paints
   and open windows by workspace. Paints count redraws, not display refreshes
   or GPU work. The Orbit calendar shows session window and indexed file counts.
6. **Settings**: live Orbit / Alpenglowed switcher, five accent colors, Floating vs
   Auto-Tile layout, keyboard shortcuts, and About Space.
7. **Clocks**: Space or Enter starts and pauses the stopwatch. Escape leaves
   elapsed time intact. Press R, click Reset or reopen the window to clear it.
8. **Hex Inspector**: open a binary file from Files or click a sidebar row to
   inspect up to 512 saved bytes. Each row shows eight bytes and, when space
   permits, the corresponding printable ASCII characters.
9. **Tasks**: interactive SpaciousFS `/tasks.txt` checklist with completion progress
   bar and up to ten rows. Up/Down moves the selection. Home/End selects the
   first or last row, as in Files and Base Converter. Click a row or
   press Enter with an empty input to toggle it. Enter with text or Add Task
   appends an item and brings it into view. The first addition creates the file.
   Tasks accepts `[ ] ` or `[x] ` followed by 1–55 bytes of text per line.
   Unsupported files open read-only. If another app changes the file, Tasks
   rejects the save and keeps the typed text. Relaunch the desktop to reload.
10. **Component Graph**: search for `graph` or type `open graph` in Terminal.
    Each redraw follows live domain bindings to published guest objects, newest
    domain first. Use Up/Down to scroll. An arrow from Realm marks its current
    object link. Repeated launches can have the same name but different IDs.
    Loaded means ready or waiting for input, Running means inside an entry call,
    and Exited means the call returned or the window closed or faulted. An exited
    object remains visible while its domain binding exists. A desktop window
    without its own component has no separate row. See [graph access](../architecture.md#components).
11. **Reader**: use Up/Down in Files and press Ctrl+R or click Read. Reader wraps
    and scrolls a read-only snapshot of up to 4096 bytes; larger files show a partial
    label. Binary control bytes in the Files preview route to Hex Inspector instead.
    Files supplies saved bytes to Reader's separate SCI domain. Reader has no storage access.
12. **Base Converter**: search for `Base Converter` or type `open base` in Terminal.
    Click a row or use Up/Down to enter decimal, hexadecimal or binary digits.
    Backspace removes one digit in the selected base. Space clears the value.
    Inputs above 4,294,967,295 leave the last valid value intact.
13. **Calendar**: open from search, `open calendar` in Terminal, or the Calendar
    button under Orbit's clock. Browse months with Left/Right or the arrow
    buttons. Enter or Today returns to the current month. Browsing leaves
    the clock popover on today's date.

### CLI / Filesystem SCI v2 Apps (`runapp <app>`)

`calc`, `notes`, `hd`, `sysmon`, `bench`, `files`, `clock`, `sum`, `man`, `sysinfo`,
`grep`, `wc`, `tree`, `diff`, and `desktop`.

`runapp notes` and the windowed editor share bounded insert and erase operations
in `components/text/text-edit.in`. The serial app also has Ctrl+F search and
a Ctrl+E command prompt. It edits one file at a time. At the `space>` prompt,
`vro [file]` opens Space's ANSI editor on the same volume as the desktop.
Both `vro` commands use native Space editors, not the upstream V executable.

## Module Ownership

- `components/desktop/desktop-chrome.in`: framebuffer primitives using the
  [display owner's surface and pitch](../architecture.md#framebuffer), rounded
  rectangles, frosted surfaces, Geist Regular/Bold/Mono typography via the
  kernel-linked `font-ttf.in` / `SpaceGeist.ttf` TrueType renderer, geometric
  app icons for all 13 apps and CMOS RTC clock/calendar math.
- `components/desktop/desktop-wm.in`: both shells share one Inauguration
  `DesktopWindow` slot per app for geometry, stacking order, focus and workspace
  membership. Minimizing preserves the record. Closing releases the slot,
  and creating a window replaces the whole record before assigning focus.
- `components/desktop/window-terminal.in`: prompt editing, scrollback rendering and cursor.
- `components/desktop/window-files.in`: directory rows, action keycaps and preview.
  `window-files-controls.in` maps focused events to actions in both domains.
- `components/desktop/window-editor.in`: private drafts, UTF-8 navigation,
  viewport, text and save keycaps. `desktop-editor.in` owns the trusted tab
  strip, original file versions and save checks.
- `components/desktop/desktop-apps.in`: the command interpreter, storage operations
  and the host side of the SCI window clients.
- `components/desktop/window-settings.in`: Settings tabs, input and rendering.
  The desktop validates each requested change against the focused click.
- `components/desktop/window-clocks.in`: UTC display, stopwatch state, hit testing
  and painting. The desktop samples the RTC; the supervisor supplies elapsed ticks.
- `components/desktop/window-calc.in`: Calculator state, history, keypad and
  evaluator, including requests from Terminal and the launcher.
- `components/desktop/desktop-reader.in`: Files routing and bounded SpaciousFS snapshots.
- `components/desktop/window-reader.in`: document layout, scrolling and painting at CPL3.
- `components/desktop/window-hex.in`: file list, offsets, hexadecimal and ASCII columns.
- `components/desktop/window-tasks.in`: checklist input, selection, scrolling and rendering.
  `desktop-apps-extra.in` validates changes and saves `tasks.txt`.
- `components/desktop/window-graph.in`: scrolling and rendering the supervisor's live snapshot.
- `components/desktop/window-monitor.in`: guest statistics and open windows by app role.
- `components/desktop/window-calendar.in`: month browsing. `desktop-calendar.in` holds the shared
  [Crepus day grid](../ui/apps/calendar/calendar-day.crepus) for Calendar and Orbit's clock.
- `components/desktop/desktop-radix.in`: private unsigned value and input handling for
  the [Base Converter view](../ui/apps/radix/base-converter.crepus). Its Crepus column sets the repeated row bounds, selection styles and footer. The driver uses those bounds for pointer selection too.
- `components/desktop/desktop-gnome.in`: Orbit chrome, Overview, Dash, and popovers.
- `components/desktop/desktop-alpenglowed.in`: numbered workspace strip, command bar, and
  tiled stage.
- `components/desktop/app-desktop.in`: SCI v2 entry, kernel/APP-API v1 dynamic imports,
  PS/2, VirtIO keyboard, USB HID and serial control loop, and live mode switcher.

## Verification

```bash
export BUILD_DIR=/tmp/space-images
bash scripts/build-images.sh
IN="$IN" bash scripts/check-window-isolation.sh
python3 scripts/check-component-graph.py --in "$IN"
python3 scripts/check-desktop-interaction.py --in "$IN" --image "$BUILD_DIR/standard.bin"
python3 scripts/check-desktop-shells.py \
  --image /tmp/space-images/standard.bin \
  --out-dir /tmp/space-desktop-shells
```

The graph check exercises denied reads and replaced links. The stock QEMU gate
opens and closes Calculator beside the graph, then runs `clock`, `sysinfo` and
`clock` from the boot prompt. The completed runs leave no bound rows. On
restart, the six window records retain their identities and the realm link
moves from the viewer to a new desktop object in the reused domain.

## Runtime Scope Note

All 13 window clients run in separate [CPL3 domains](compositor-client-split.md#native-sci-window-clients).
`app-desktop.sci` still runs at CPL0 on a cloned identity map with direct kernel
imports. It controls placement, chrome, focus, storage and command execution.
The desktop can access their memory. Clients cannot access each other's
private pages or call the desktop's privileged imports.
