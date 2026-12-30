# Compositor / Client Split — Design

- **Status**: groundwork (design + first proof behind a check)
- **Date**: 2026-08-13
- **Scope**: `components/display/display.in`, `protocol/display.in`, SCI loader / domains

## Shell and layout boundary (2026-10-19)

The original Space desktop uses a command bar and tiled columns, with
floating controls and application actions. This is shell/layout policy, not a
reason to move application state or authority into the compositor or nanokernel.
Keep command dispatch, layout, input/seat, surface presentation and applications
modular; see the [command desktop design](plans/2026-10-19-command-desktop.md).
The existing SPDP and shared-page ownership rules below remain authoritative.
A future Wayland adapter must translate into these native contracts rather than
replace them with foreign kernel semantics. Neither source modularization nor a
kernel-linked window demo establishes isolated SCI desktop services.

## Native SCI window clients

On the standard image, Orbit and Alpenglowed use the same [SCI clients](../sci-schema.md#desktop-window-images).
The host sends a [bounded request](../protocol/window.in) for each event. The
supervisor checks the desktop domain and lease generation, gates keyboard and
local pointer input on focus, and copies two reply words back. Tasks append
can also return a fixed 48-byte text field and Text Editor save can return
up to 16,383 bytes from the active draft. Launcher
preview and Terminal evaluation can enter Calculator without a surface.

Clocks receives UTC as two 32-bit fields in the draw argument: YYYYMMDD in
the upper half and seconds since midnight in the lower half. The supervisor
checks the RTC field ranges and appends a 100 Hz tick sample at byte 104 of
the guest mailbox. The stopwatch uses ticks independently of the wall clock.
The client has no CMOS access, timer import or pointer into the desktop.

Calendar receives the same date field on open and draw, without seconds or
ticks. Opening seeds the month before the first input batch finishes. Calendar
owns the browsed month and returns YYYYMM. Orbit's popover shares the grid
code but always highlights the desktop's current date.

Calendar, Text Editor, Files, Base Converter, Settings and Tasks retain
[View IR](../components/crepus-view.in) layout in 64 KiB of private RW/NX
memory at `WINDOW-VIEW-BASE`. The supervisor maps separate pages per client,
keeps the image RX and clears the entire cache on close, failed activation
and before granting a new lease. The cache never crosses the mailbox or
pixel loan. Classic and the desktop shell allocate their own caches.

Within one lease, the owner supplies a repeat key (for example a calendar
day). Within that template instance, `style.id` identifies an element across
branches, otherwise its active structural path does. A changed branch,
binding, scale, theme or layout advances affected generations. Replacing a
cache entry assigns a new scope. Never use an element address as a handle or
compare local IDs across leases. The driver replays paint even on layout hits
because a client can receive a cleared surface.

The [launcher probe](../scripts/check-crepus-launcher.sh) verifies six cold
layouts, none on reopening and two after moving selection. It compares
restored row pixels and checks that untouched rows stay identical. The
[window probe](../scripts/check-window-isolation.sh) checks reuse between
editor events and all cache words on reopen after a fault.

To check the shared renderer boundary, run `python3 scripts/crepus_view.py --check`
with Crepus 0.16.5, then `python3 scripts/check-inuit-views.py ../inuit/target/debug/inuit`
with Pillow and a separately built Inuit CLI (tested at `3052984`). The
[host check](../scripts/check-inuit-views.py) renders the embedded v7 bytes
with SpaceGeist in two binding states. It checks text, search placeholders,
Files actions, repeated rows, open and completed task labels and colors,
and both the 64×24 Esc and 44×20 Enter keycaps. It checks the embedded
inventory against registered `.crepus` sources before rendering each owner.
Files leaves four pixels between the label and shortcut. The check renders
Open and Edit at 48×26 and Read at 38×26, verifies the text fits and checks
that Read still exports `open`. The Classic search field uses its own dark
surface and zero padding. At 643×16, replacing the placeholder with `Clock`
and editing `Cloc` to `Clock` must each change pixels. At widths 34 and 35,
the check compares each frame to its wide crop. The final `k` starts at
column 34 (zero-based), so only the wider crop shows the edit.

To test the freestanding renderer too, build a trusted Inuit checkout with
`INUIT_INAUGURATION=required sh scripts/inuit-payload.sh` from its root.
Keep the manifest, binary and fixups together. From Space, with NASM and
`qemu-system-x86_64` on PATH, run:

```sh
python3 scripts/check-inuit-payload.py ../inuit/tools/inuit-payload/inuit-render-x86_64.json
python3 scripts/check-inuit-views.py ../inuit/target/debug/inuit \
  --payload ../inuit/tools/inuit-payload/inuit-render-x86_64.json
```

The [payload check](../scripts/check-inuit-payload.py) compares the relocated
image with the expected bytes and rejects malformed copies in a temporary
directory. It recomputes the digest for invalid relocation records so they
reach the bounds and duplicate checks.

The [loader](../scripts/inuit_payload.py) verifies both file hashes and
relocates a private copy to 2 MiB. The hashes check consistency with the
manifest, not authorship. The [standalone guest](../scripts/inuit-guest.asm)
boots once per template and size. Each marker means every BGRA byte matched the CLI:
direct draw (`D`), exported scene replay (`P`), retained draw (`R`) and
unchanged reuse with zero repaint (`U`). The second `DPRU` uses new bindings
with the same cache and retained pixels. The probe then overwrites the 8 MiB
scratch arena and restores the original bindings without clearing the cache
or surface. `A` means the retained draw matched the first CLI frame again.
Inuit `5180671` passed all 16
templates in both states at CPL3. The supervisor keeps the reference frames
private, enters user mode for each renderer call and compares pixels after
`syscall`. Four separate boots check the exact page fault address and error
for reading supervisor memory, writing code, executing scratch and crossing
the stack guard. For Files and launcher search the probe also asks Inuit for
the first focusable control. Its ID must match the visible, focused record.
The Files buttons must export `open` and `edit` respectively, while search
must export an input without a button action.

The standalone probe does not exercise the SCI loader or dispatch client input.
To run Inuit inside the real Files client, use a separate build directory and
the same trusted payload and CLI:

```sh
export BUILD_DIR="$PWD/build/inuit-files"
export INUIT_PAYLOAD=../inuit/tools/inuit-payload/inuit-render-x86_64.json
bash scripts/build-images.sh
bash scripts/check-window-isolation.sh
python3 scripts/check-inuit-isolation.py
python3 scripts/check-inuit-files.py --image "$BUILD_DIR/standard.bin" \
  --inuit ../inuit/target/debug/inuit --out-dir "$BUILD_DIR/files-screens"
```

With `INUIT_PAYLOAD` set, the window isolation probe checks the renderer
against the build's `inuit.bin` before packing boot record 67. Without it,
the probe ignores leftover renderer files. The minimal image omits Inuit.
The supervisor maps
the renderer RX and its descriptor and SpaceGeist font read-only and NX in
Files. It clears the private 8 MiB scratch arena and tile page on revocation.
The renderer runs at CPL3 with Files' existing memory and display grants and
no imports. It has the same authority as Files, not a separate domain.

The [Files client](../components/desktop/window-files-inuit.in) renders Read
(38×26), Edit and Open (48×26) from the embedded button views. Read and Open
share a template but retain separate labels and tiles. Enter (44×20), Ctrl
(32×20) and R (20×20) share the keycap view. Each tile persists until its
own highlight changes. Enter shares the request page. The last 32 KiB of
the private 8 MiB allocation holds one page per smaller key and two per
button, excluded from the scratch length passed to Inuit. No additional
mapping is required. The Files client still routes clicks through `view-hit`.
The Inauguration driver paints the remaining controls and handles
the entire view when the record is absent. A malformed descriptor refuses
Files activation. A renderer error fails the draw instead of switching drivers.

In QEMU, [the live check](../scripts/check-inuit-files.py) compares all 1,920
keycap pixels against Inuit `5180671` at rest, while Ctrl is held, on release,
over Read, over Edit, after leaving Edit and on return. Holding Ctrl lights
only that key. Read highlights both Ctrl and R; Edit highlights only Enter.
For rounded corners the check estimates coverage from the red channel of the white-backed CLI
image and composites the fill over the sampled toolbar color. This checks
the current opaque entry, not native alpha output.
In Orbit and Alpenglowed, clicking Edit opens `README.md` in Text Editor
with 89 unmodified bytes. Read and Ctrl+R open the same 89 bytes in Reader.
The check switches to `test.sci`, compares Open, switches back to verify
Read and Edit return, and checks that Open loads 40 bytes in Hex Inspector.
The [lease check](../scripts/check-inuit-isolation.py)
verifies code and font write protection, the scratch guard, zeroed scratch on
reopen and denial of Calculator access in both shells.

Files receives up to 16 names, sizes and types, plus at most 512 bytes of
preview in a private read-only page. Each draw clears the page and copies
only the populated entries and preview bytes. The client handles layout,
UTF-8 wrapping and input. The host derives the same action from the focused
event and rejects any mismatch. Only the host selects paths, creates files,
deletes the selected entry or sends saved data to a viewer. The probe sends
a forged delete in both shells, then opens the original binary. It also
tests a read of Terminal code in Orbit and a snapshot write in Alpenglowed.
After each fault, closing and reopening Files lets Reader open `README.md`.

Reader's OPEN and SET carry the count
at +8 (−1 on read failure), source size at +16, a terminated 32-byte name
at +24 and up to 4096 inline bytes after the 104-byte host request. The
supervisor checks the extent, clears a private page and copies only the
reported bytes. Reader sees that page read-only and non-executable at
`0x40009000`, with no storage grant or host address. Close and fault wipe
the page. Reader wraps UTF-8 text using copied mono masks, renders the
partial label and returns the snapshot length and first visible row.

Hex Inspector uses a different physical page at the same virtual address.
OPEN and SET carry byte count at +8 (−1 on failure), file count at +16 and
selected row at +24. The inline area holds up to 512 raw bytes followed at
offset 512 by up to sixteen terminated 32-byte names. The supervisor checks
the counts, selection and names before replacing the snapshot. The desktop
chooses the file from Files or a visible sidebar click and reads it itself.
Guest replies report length and selection but never authorize a read.

Component Graph receives a snapshot of up to 63 bound domains in its draw
mailbox. The supervisor samples before entry, so the viewer sees itself as
Loaded and the calling desktop as Running. The client can truncate its own
copy of a name without changing the registry. It receives no graph grant.

System Monitor receives guest uptime in seconds and free kernel heap in MiB
from the supervisor. The desktop supplies its completed frame count and one
four-bit workspace number per app role (zero means closed). The client draws
the list from shared names and icons. No title pointers, window records, timer
imports or heap addresses cross the boundary.

Tasks receives ten completion flags and ten 56-byte label slots on draw.
The client keeps its draft, selection and scroll position in its private page.
On focused input it can request a toggle by one-based row number or append
1–48 printable ASCII bytes. The desktop rejects malformed requests and full
lists, checks the inode, creation time and original bytes of `tasks.txt` before
writing, then reads the file back. Only a successful append clears the draft.
The client cannot supply a path, replace the file or request a filesystem grant.

Text Editor has sixteen private 16 KiB RW/NX buffers starting at `0x40010000`.
OPEN and SET seed one buffer from inline bytes at +104, with length at +8.
Bytes 60–63 carry the host's tab index, dirty flag, read-only flag and status.
The editor keeps each caret, viewport and vertical goal in its private state
page. Close and fault wipe every draft. The desktop draws the tab strip so the
client cannot relabel a save target or supply a path.

Only focused Ctrl+S or a click on the save shortcut can return draft bytes.
The supervisor selects the buffer using the original tab index. The desktop
requires a dirty writable tab, matching length and text without binary control
bytes. It checks the inode, creation time and original contents before writing
and reads back the result before clearing the dirty mark. The editor controls
the saved text within those bounds. Tabs share one editor domain.

Terminal draws up to 18 lines of 88 bytes each using the read-only mono atlas.
It edits a private prompt. The desktop independently records up to 80 bytes of
focused input using the same editing rules. Only Enter with a matching length
can submit that host record. Terminal's EVALUATE operation recognizes commands
for both Terminal and Alpenglowed's `>` launcher. The desktop checks the proposed
action against its own input and takes arguments only from that input. Closing the window clears
the draft. The transcript stays in the desktop for the session.

Settings opens on Desktop Shell and keeps its tab in private memory. DRAW
packs shell, layout, wallpaper, accent and left-column percentage into the
low five bytes of the argument, in that order. Only a successful focused
CLICK can request a change. The desktop records the last authorized sidebar
selection and checks both reply words against the [control](../components/desktop/window-settings-controls.in)
at the original point and extent. The guest cannot supply a new hit area.
The desktop applies the preset, accent, shell, layout or split itself.

Each client draws its own content using a read-only glyph atlas and up to
8 MiB of RW/NX pixel pages. It sends create, attach, full damage and commit
through a page channel. After user execution stops, [the supervisor](../components/runtime/window-surface.in)
validates the entire batch against the assigned extent before copying clipped
rows. The desktop keeps the screen coordinates. Close or fault clears the
state and channel, unmaps and wipes the pixel loan and ends focus. The slot,
domain and backing allocation remain reserved for reuse.

Both shells request `WINDOW-PRESENT` from the supervisor. It checks the
caller, capability, owner, lease and bounds before consulting the slot's
last commit. A match replays the reply and blits the existing pixels at the
current position without entering the client. The supervisor keeps 1,688
bytes per slot for the request and reply, including space for the longest
inline transcript. It compares the local dimensions, colors, arguments and
inline data byte for byte. Moving a window changes only the destination.
Clocks, System Monitor and Component Graph still draw on each paint because
the supervisor supplies live samples.

Every entry into client code invalidates that slot first, including launcher
evaluation: the guest can write its pixel loan while running. Only a successful
DRAW with a validated commit can satisfy a later PRESENT. Revocation wipes the
cached request with the loan. The guest still receives DRAW and uses the same
SPDP batch. This skips client rendering, not the shell's composition pass.

The desktop publishes and focuses a window only after OPEN succeeds. If the
domain table is full, the loader returns the unpublished grant and component
record. A previously loaded kind can still reopen in its retained boot slot.
`scripts/check-window-isolation.sh` compares one and five Base Converter leases
with all domains occupied. Each reopen starts at zero, a refused Clocks launch
leaves input with Base Converter, and both runs end with the same object and
grant counts, checkpoint and unallocated heap.

Each synchronous window call gets 50 user-mode timer interrupts, about half a
second at 100 Hz. The supervisor enables IRQ0 before the first user instruction
and counts ticks in the activation record. On expiry it discards the interrupted
frame, returns `-2` and revokes the window just as it would on a fault. This
budget covers client execution only. It assumes a functioning guest timer and
does not bound kernel work or schedule other windows during the call.

Each call starts with a clean 112-page stack and a supervisor-supplied return
address. After return, fault or timeout, the domain manager clears pages the
guest wrote and always clears the return frame, which the supervisor wrote
through a separate mapping. The isolation probe checks three disjoint stack
pages on each Calculator entry, including one above the initial stack pointer.

`scripts/check-window-isolation.sh` builds probe copies of the clients.
Calculator stamps its private DRAW count into two by two pixels. In Orbit
and Alpenglowed, typing X then Y changes the Editor text twice while the
stamp and Calculator keypad pixels stay identical. Clicking Calculator and
entering `42` advance the count and change its display. After close, a
preview read at `0x70001000` faults at CPL3 in each shell.

With all domain slots occupied in Orbit, Base Converter covers parts of Files
and Calculator. Its probe commits a magenta buffer during DRAW, then reads
Calculator at `0x6D000040` or spins without returning. QEMU records the CPL3
page fault or 50 timer interrupts in Base Converter. Both frames show
“Unavailable” instead of magenta. System Monitor advances its frame count
while it still lists the failed window. Closing restores the same 500 × 115
pixels across both underlying clients. Calculator accepts new input and
advances its DRAW count, and Base Converter reopens at zero after each failure.
These checks exercise recovery after the activation ends, not simultaneous
execution of the clients.

In both shells the editor deletes `é` from `aébc`, saves `abc` by pointer,
and fails to save on an unrelated key, an embedded NUL or an oversized reply.
Reading Terminal at `0x65000040` faults at CPL3. Reopening restores the saved
bytes. A same-length external replacement survives a stale Ctrl+S in Orbit.
In each shell Clocks faults on a read of Calculator's entry at `0x6D000040`.
System Monitor faults on a read of Clocks, then Clocks reopens successfully.
In Alpenglowed, Calendar crosses December into January, faults on a read of
Clocks at `0x6F000040` and reopens with the original December pixels.
Component Graph then faults reading Calendar at `0x6C000040`. Calendar still
responds to the next month key in the same session.
Reader faults on a snapshot write and a read of Calculator's entry. Closing
and reopening from Files restores the same document pixels after each fault.
In both shells Hex Inspector switches from `test.sci` to `README.md` and back,
faults on a snapshot write and a read of Reader at `0x6B000040`, and recovers
the original binary rows after each reopen.
In both shells, the desktop rejects a Settings shell request from empty space
and a value with extra high bits from a shell card. Settings then faults on
a read of System Monitor at `0x68000040`. Reopening restores the Desktop Shell
tab and a real card click switches desktops.
Stock QEMU records CPL3 faults on a sibling code read, a supervisor read and
a post-close pixel read. The check also compares Calculator pixels across focus
changes and relaunch and rejects a commit wider than the assigned surface.
It then spins Calculator without a syscall, checks the unavailable window and
converts 165 in Base Converter in the same desktop session.

## Protected client text ownership (2026-10-25)

The [protected typography continuation](plans/2026-10-25-protected-client-typography.md)
keeps the existing SCI/SPDP ownership boundary while moving mature DejaVu
coverage and measured label advances into each protected client's private heap.
Window layout policy is shared independently of the legacy/protected text
provider. No compositor text buffer, kernel font pointer or new IPC mechanism is
introduced; this library seam is not a font-service isolation claim.

## Private owned canvas / original viewer checkpoint (2026-10-24)

A separately imported private native canvas library owns staging/accepted frames
and leases existing SPDP surfaces. Checked stopped uploads from native VM objects
publish only after full copy and validation; uncertain close retains ownership.
The [canvas evidence](plans/2026-10-24-native-canvas-upload.md) proves two real
protected producers, exact pixels, revocation and teardown controls. The later
[original fbv profile](plans/2026-10-24-linux-framebuffer-app.md) translates one
bounded Linux device mapping onto that contract and the existing renderer.
No second renderer, IPC fabric, foreign frame ledger or physical scanout map is
introduced. These libraries remain kernel-linked, explicitly imported prototypes;
ordinary launcher integration, concurrent tiling and interactive foreign seat
routing remain required work.

## Keyboard editing checkpoint (2026-10-24)

The protected default still uses the existing SPDP seat and shared-page frame
contracts. Normalized key values and private client cursor state now support
interior edits, with real PS/2 input and independently specified caret pixels.
No new input channel or compositor-side text buffer is introduced. See the
[keyboard/editing contract and receipts](plans/2026-10-24-keyboard-editing.md)
for bounds, USB model-only evidence and remaining keyboard limitations. The
standard client editor is still an eight-byte field, not a full text editor.

## Problem

Classic compositor windows live in the kernel's address space. The window
manager (`comp-*` in `components/display/display.in`) is kernel-linked: window records,
terminal ring buffers, the ~8 MB backbuffer, and the cursor all sit in the
kernel heap/identity map. The surface pipeline (`dsp-*` in
`components/display/display-spdp.in`) uses a wire protocol (`protocol/display.in`, SPDP), and
a bounded SCI producer now exercises complete frame transport. The persistent loop
(`dsp-run`) blocks on `hlt()` with no wakeup source after `preempt-stop`.

The goal is a model where **SCI components own surfaces** in their own memory
domains and a compositor **blits** them. Space already has the two primitives
this needs:

- **Channels** (`components/core/channel.in`) — typed ring buffers, including
  cross-domain shared-page channels, for SPDP messages (32-byte fixed frames).
- **Memory domains** (`components/core/domain.in`) — per-component page tables with
  `domain-create-shared-page` for exporting a surface to the compositor.

No new IPC mechanism should be invented. SPDP over a cross-domain channel +
a shared framebuffer page is the whole story.

## Target architecture

```
  client component (domain A)              compositor (domain B / kernel)
  ┌──────────────────────────┐             ┌───────────────────────────┐
  │ owns surface buffer      │             │ blits surface into fb      │
  │ writes pixels, damage    │             │ + decorations + cursor     │
  └───────────┬──────────────┘             └─────────────┬─────────────┘
              │ SPDP msgs (cross-domain chan)           │
              │ shared page (surface memory)            │
              └──────────────────────────────────────────┘
```

Message flow (already defined in `protocol/display.in`):

1. Client `SHM_CREATE_POOL` — allocate a shared page; **the compositor maps
   the client's shared page** rather than allocating kernel heap.
2. Client `COMPOSITOR_CREATE_SURFACE` → gets a surface id.
3. Client `SURFACE_ATTACH(sid, pool, offset)` — bind a buffer slice.
4. Client writes pixels into its shared buffer (owns the memory).
5. Client `SURFACE_DAMAGE(sid, x, y, w, h)` + `SURFACE_COMMIT(sid)`.
6. Compositor recomposes only the damaged region and blits (damage-rect
   compositing from the current compositor applies directly).

## Phasing

### Phase A (done in this change)
- `docs/` design (this document).
- Self-contained in-kernel proof: shell command `dsp demo` drives the existing
  `dsp-*` surface pipeline with a client-side pool buffer filled with a
  recognizable pattern, then composites once. Gated by
  `scripts/check-spdp-composite.sh` (screenshot pixel assertion).
- Fix the two correctness bugs found in the dsp path:
  - `dsp-run` allocates a 32-byte message every loop iteration and never
    frees it (heap exhaustion) — move the buffer outside the loop.
  - `dsp-composite` reads `pool + offset + w*h*4` with no bound against the
    pool size (OOB read into the heap) — add pool-size tracking and clip.

### SCI transport and one-page client-pixel proof

`dsp sci left` and `dsp sci right`, with `fixtures/spdp-sci/client.in` loaded
by `scripts/check-spdp-sci.py`, synchronously run a real SCI producer in its
memory domain. Four initial complete 32-byte SPDP frames (three on a resumed
geometry update) travel through the loader's
existing ring page and control surface geometry. `chan-page-*` validates a
captured ring header and publishes/consumes whole four-word frames; malformed
or partial frames do not advance the head or reach the dispatcher.
Scheduler-backed CSP channels retain their own layout.

The fixture packager reads the canonical named capability metadata emitted
beside the SCI artifact, verifies unchanged source/protocol hashes,
then validates exact component/target/entry, names, interfaces and operations.
It translates the compiler's ordinal SCI mask into Space's fixed memory/display
mask20, refusing unknown/duplicate/missing rights or an unexpected ordinal mask
before replacing any output. This is Space packaging policy, not a compiler
capability-name policy.

The existing memory+display capability bits enable one separate zeroed pixel
page at client VA `0x70001000`. The additive runtime-loader APP-API display
extension is VA@72, size@80, pool-id@88; these fields are explicitly zero for
nongranted launches. The required manifest bits (verified against the caller
ceiling) are the effective minted rights and APP-API grants; a permissive caller
ceiling alone never enables the pixel mapping. The loader retains physical-page/domain/size/grants
provenance privately and exposes it to synchronous kernel proof orchestration
only after the client returns. Pool adoption validates that record and active
domain, never client-writable descriptor values or physical pointers. The
client writes an asymmetric red/green 64x16 pattern and sends create/attach/
damage/commit, omitting SHM_CREATE_POOL because the granted pool already exists.
The fixture deliberately forges its descriptor after writing; adoption still
uses the trusted loader record. General SHM_CREATE_POOL remains zero-initialized.

This is a bounded **single-client pixel proof**, not authenticated cross-client
surface ownership, seat input, or an interactive SCI desktop window. Its live
domain retains the page; reclamation is not introduced. The synchronous drain
adds no scheduler/wakeup mechanism. The optional QEMU check exclusively uses
the fixture slot at physical `0x2f0000`, bounds the fixture below
the 3MiB heap, checks both geometries and old-rectangle removal, and validates
actual SCI-generated pixels. `check-spdp-page-frames.py` covers malformed frame
and grant/adoption refusals under all compiler profiles.

### Bounded synchronous instance reuse

The proof loads one SCI v2 instance on `dsp sci left`. Subsequent `left`, `right`
and `destroy` commands reenter that same retained entry/domain with fresh trusted
argument strings; they do not reload code, mint another capability, or allocate
another heap/ring/pixel page. Before reentry the kernel validates the active
domain/PML4, original capability target and exact rights, retained image entry
bounds, and one captured drained ring header. Malformed or undrained rings are
rejected without resetting/dropping frames. A new load invalidates this one
current-instance record; this is not a multi-client registry.

All 96 writable cap-info bytes are reconstructed from private loader state before
entry, including fresh args and the original heap/ring/pixel mappings. The fixture
forges descriptors and its args pointer between entries; its persistent heap word
lets `right` move the existing surface without creating another one. Existing
ring head/tail positions are preserved. The kernel checks successful domain entry
and restores the previous domain after return. Resume itself performs no allocation.

`destroy` retires the surface, not the producer. A repeated destroy is harmless;
`right` requires a live surface with its original pixel loan. `left` creates a
fresh surface even after teardown. The QEMU check reserves all but the final
domain and grant, then checks eight reopen cycles with one load, unchanged
ring and pixel pages, checkpoint, grant count and heap. Allocation counters
bracket each reentry so a shell checkpoint between commands is independent.
`check-sci-resume.py` covers descriptor reconstruction and invalid
domain/cap/entry/header/pending-frame/switch controls under all profiles.

This remains explicit kernel-driven synchronous reentry, not scheduled execution,
seat input, multi-client authority, frame reclamation, or hardware-fault recovery.

### Logical teardown

The existing SURFACE_DESTROY and SHM_POOL_DESTROY requests now retire visible
state. Surface destruction marks an explicit tombstone and clears attachment,
geometry and commit state; later requests to that dead slot are ignored. IDs
are not recycled before `dsp-init`, so this does not solve the existing
32-surface/session limit. Pool destruction clears the compositor mapping/size
and detaches only surfaces referring to that pool. Repeated or out-of-range
destroy requests are harmless. Other live surfaces and pools remain intact.

This is logical teardown, not allocator reclamation: a pool may be a borrowed
loader-granted page, so the compositor never frees its underlying frame.
`dsp sci destroy` runs a real SCI producer sending both teardown frames. The
QEMU proof checks colored pixels before destruction and blue background after,
including a repeated destroy request. `check-spdp-lifetime.py` executes actual
handler/state functions under all profiles with dead-slot, invalid-ID,
other-surface and reattachment controls.

The full SPDP repaint draws surviving surfaces in creation order, then draws
the cursor once. Erasing the previous cursor after this pass would overwrite
live pixels. `check-spdp-composite.sh` also boots a test entry with three
independent pools clipped at the right and bottom edges. It compares the full
QEMU scanout before and after removing the middle surface and then detaching
the foreground pool. This checks stacking, not isolation between clients.

### Checked presentation of one client-owned backing

The legacy compositor and the single-owner model share the 32-bit-pixel extent
check in [`display-spdp.in`](../components/display/display-spdp.in). The supervisor-side
[model](../components/display/display-spdp-owned.in) consumes existing four-word SPDP
frames. It is compiled separately: the boot image exports linked functions, so
importing privileged registration into that image is not a private API boundary.
The model is neither a new channel nor a guest-callable entry point.

1. **Register in the supervisor.** The supervisor authenticates the endpoint,
   allocates or resolves its pinned, client-writable shared page, and passes its
   own mapping, usable byte extent (at most 4096), and fixed pixel dimensions to
   `dsp-owned-register`. A nonzero return is the generation of this registration.
   The owner is the capability's target object, not a window index or a Mach port.
   Registration, frame dispatch and presentation require domain zero and call
   `cap-check(cap, owner, cap-memory() | cap-display())` against the real cap slot.
   Only the supervisor supplies the owner, generation, cap, backing and placement;
   it must establish the page's provenance itself. None are wire arguments.
2. **Write and commit.** The client owns the pixel contents. Local surface and
   pre-granted pool IDs are both zero. Send CREATE_SURFACE, ATTACH (aligned byte
   offset), DAMAGE (one nonempty rectangle in surface-local pixels), then COMMIT.
   Dimensions and tightly packed 32-bit pitch stay fixed. The complete attached
   image must fit the backing; damage must fit the image. Arbitrary pool creation,
   foreign IDs, and a second pending damage/commit are refused. `dsp-owned-frame`
   returns one for acceptance, zero for refusal; do not fall back to `dsp-handle-msg`.
3. **Present while the producer is stopped.** `dsp-owned-present` copies just
   the committed rectangle through the existing clipped framebuffer primitive,
   including zero-valued pixels. Layout supplies the content origin and clip.
   One successful presentation consumes the damage. This does not snapshot the
   page or support asynchronous writers, full-window expose, or resize.
4. **Retire before reuse.** Either local destroy request retires the entire loan
   (a surface destroy requires a created surface). On exit, failure or revocation
   the supervisor can call `dsp-owned-close` even after the cap check starts
   failing. It must serialize dispatch, presentation and retirement and close
   before unmapping/freeing the backing or reusing its cap slot. The adapter
   forgets the mapping, never frees it, and does not recycle its generation.

`python3 scripts/check-spdp-owned.py --in /path/to/in` compiles the production
adapter, capability checks and pixel clip into native executables. It checks a
nonzero attach offset, partial damage, unchanged neighboring pixels and row
padding, revoked authority, stale generations and close/reopen. The flexible
registration API is not linked into the boot image.

### Display metadata before a window exists

`darwinrun --display-info client ...` lets the main context read the active output's logical work rectangle. The root shell consumes the switch before constructing argv. The supervisor requires realm display authority, binds a private query endpoint to the activation's domain, and clears the owner on return or fault. No pixel pages, ring, input seat, focus or window are needed or granted. Native linked clients and the CPL3 ARM translator use the same operation. Neither `--surface` nor `--modal` implies this opt-in.

The [x86-64 query](../protocol/darwin-surface-loan.h) takes RAX=`0x3000114`, RDI=byte count, RSI=writable destination. The 16-byte form copies just the logical work rectangle `(x,y,width,height)`. The 40-byte form appends the full logical output rectangle and its scale numerator and denominator. Both use signed little-endian 32-bit fields and Space's top-left coordinate system. One call reads all requested fields from the current output, including after a scale change. The entire destination is validated before copying. Success returns zero. Errors set carry with `EACCES` (13) for missing authority or a worker, `EINVAL` (22) for a wrong size, `EFAULT` (14) for a bad destination, or `ENXIO` (6) for an unavailable output. The result contains no mapping addresses, stride, device handle or loan generation.

### CPL3 Darwin loans: bounded pixels or a focused modal

`darwinrun --surface`, `--work-surface`, `--focused-work-surface` and `--modal` request distinct loans
**from the shell**; the switch is not passed in guest argv. The
[activation](../components/darwin/darwin-linked.in) requires a root caller, realm
memory/display rights and an empty, idle compositor. The modal requires a native
x86-64 guest, realm input authority, a ready PS/2 mouse and an output
large enough for the window. Neither serial access nor guessing a generation
grants presentation or input. The guest cannot select a backing, endpoint,
recipient, placement or physical address.

| Launch | Guest pixel VA | Content | Row pitch | Focused seat |
| --- | --- | --- | ---: | --- |
| `--surface` | `0x62000000` | 64×16, 1 page | 256 bytes | None |
| `--work-surface` | `0x64000000` | Current logical work rectangle, backed in physical pixels | pixel width × 4 | None |
| `--focused-work-surface` | `0x64000000` | Same work backing, with separately authorized focused input | pixel width × 4 | PS/2 while focused |
| `--modal` | `0x62200000` | 780×360, 275 pages | 3120 bytes | PS/2 |

Pixels are top-down little-endian XRGB8888 (`B,G,R,X` in memory). The guest
writes the pixels; only the supervisor owns and resolves the physical frame
list. Each loan additionally maps one ring page at `0x62001000`. All mappings
are initially zeroed, guest RW/NX. Last-page padding is private to the loan
and never scanned out. Surface 0/pool 0 are pre-attached at byte offset zero.

**Darwin startup window.** With `--display-info --focused-work-surface`,
AppKit checks SHOW and the seat generation before custom initialization and
again before drawing. It centers the archived content inside the granted work
rectangle at 1:1 scale. Submission still covers the entire backing. Pointer
hit testing subtracts the same inset before converting to bottom-left view
coordinates. Tab remains the Space launcher shortcut on this loan.

`NSOpenPanel` supports both fixed modal and focused work loans. A fixed
loan accepts `SHOW(0, NULL)`. Only `EFAULT` (a rectangle is required)
allows the panel to try the work path. It must then obtain display metadata,
show the exact work rectangle and verify the seat generation before touching
the backing. An authority denial stops the guest. On work surfaces the
first available button takes focus without Tab. Fixed modals keep their
existing Tab traversal.

When a startup callback runs an Open panel, AppKit hides the startup
window before showing the panel. Each handoff requires a fresh SHOW and
seat check. On return AppKit restores the original responder and repaints
the startup window, discarding pointer hits and presses from the previous
generation. Only one window owns the seat. Drawing callbacks and further
nesting cannot start another panel.

Standalone AppKit popup menus require display metadata and a focused work
loan. AppKit converts the menu's top-left point from bottom-left screen
coordinates to work pixels and rejects a rectangle outside the loan. It
hides the popup and releases its seat before dispatching the selected item.
An action that opens a picker must acquire a new generation. Neither the
menu nor its selection grants file access.

A synchronous `NSAlert` during launch can use the same focused work loan
before the startup loop begins. It checks SHOW and the seat again, presents
one centered window and hides the surface on dismissal. No second input
queue or concurrent owner is created. A work loan without input is refused.

**Reopening a modal.** The fixed modal starts visible. The main context can
hide it with `HIDE(2, generation)` and show the same backing again with
`SHOW(0, NULL)` on `0x3000115`. The guest cannot change its geometry.
Hiding clears the window and pending damage. While hidden the guest keeps
its private pages, but cannot query the seat, poll input or present. Showing
an already visible modal returns the current generation. Reattaching after
a hide discards queued input, resets the ring indices and issues a fresh
generation, just like a focused work surface. `DESTROY` remains final.

**Translated ARM window.** `--surface` maps the bounded loan into the x86-64
translator, not the ARM bus. It does not create visible chrome at startup.
The main-context operation `0x3000115` can attach the backing only at its
actual content rectangle `(101,128,64,16)` on the current origin-zero, 1:1
output. An exact match returns its generation; the translator then sends SPDP
DAMAGE and COMMIT through the same ring as a native client. The initial pixels
are zero. Key and hide require
the live generation and focused surface. Hide closes the compositor record
and repaints; a later show reattaches the same backing. The translator reserves
the loan for that receiver until deallocation, even while hidden. Activation
exit or fault unmaps the pages. This small backing cannot present a full-area window.

**Work-area attachment.** `darwinrun --display-info --work-surface client ...`
adds the independent metadata grant needed by a client that queries before
creating its window. A native linked client and the ARM translator use the
same SHOW/KEY/HIDE operation. SHOW requires an exact logical rectangle match.
The display owner rounds its four edges outward on the current unrotated
output. The supervisor budgets and maps just the required page-rounded XRGB
backing (up to the 32 MiB output limit), records the output generation and
rejects stale attachments or commits. A borderless native compositor window
uses those physical edges. No guest selects an endpoint, physical frame,
backing size, global input source, or scanout address.

After SHOW, the [ring metadata](../protocol/darwin-surface-loan.h) describes
the tight physical extent; the compositor validates full-buffer SPDP damage
against its own dimensions, never against a guest-modifiable descriptor.
On ARM the translator exposes a read-only `width,height` descriptor and a
separate RW/NX guest bus window limited to exactly `width*height*4` bytes,
only while attached and visible. These are Space loan addresses, **not UIKit
or CoreGraphics APIs**. Hide withdraws the bus window and removes the native
surface; show restores the same receiver's pixels. Final release clears the
backing before another receiver can claim it. The activation supervisor closes
the record and unmaps/frees all loan frames on destroy, normal exit or fault.

An interpreted ARM `fork` leaves the window attached to the suspended parent.
While the child runs, the translator excludes the work extent, pixels and
borrowed pointer event from its bus and rejects window and input traps.
The parent resumes with the same backing after child exit. This is enforced
by the interpreter within one activation, not by separate page tables.

**Guest ABI.** Execute x86-64 `syscall` with the number in RAX, argument in
RDI. Success clears carry and returns the value in RAX. Errors set carry and
return a **positive** Darwin errno (13 is access denied, 22 is invalid).

| Call | Argument | Successful result |
| --- | --- | --- |
| `0x3000112` QUERY | 0 | Current positive focused-seat generation; safe before touching loan memory. Denied for `--surface`, `--work-surface` and ungranted launches. |
| `0x3000110` SUBMIT | generation | 0 after consuming one valid surface request. |
| `0x3000111` POLL | generation | 1 after publishing one focused seat frame, 0 if none. Requires a live seat grant and a drained ring. |
| `0x3000116` WAIT | generation, flags | Focused work loan only. Returns 1 for one seat frame on a drained ring. Rechecks ownership and focus after every wake. |

WAIT takes flags in RSI. With zero flags it sleeps across empty polls.
`SPACE_WAIT_ONE_TICK` (1) limits the wait to one wake and returns 0 without
a frame if the next poll is empty. `SPACE_WAIT_SECONDARY` (2) enables right
button events for that call. Combine both flags (3) for a timed wait with
both buttons. POLL and WAIT without `SPACE_WAIT_SECONDARY` report only the
left button and discard any pending right button event.

The four little-endian u64 ring header words are **head, tail, capacity=8,
word-size=8**. Head and tail are word indices, either 0 or 4. Data starts at
byte 32. With equal indices the ring is empty. To publish, write four u64s
`[object, opcode, arg0, arg1]` at `32+8*tail` and then set `tail ^= 4`.
To consume, read all four at `32+8*head` and then set `head ^= 4`. This is
half duplex: consume a polled frame before submitting or polling again. The
generation is also at byte 4088 for the original bounded client; modifying
this copy cannot change authority. The [C constants](../protocol/darwin-surface-loan.h)
and [working client](../fixtures/darwin-spdp/client.c) use this ABI.

Only the app's main execution context may call QUERY, SUBMIT, POLL or WAIT.
A dispatch worker gets `EACCES` before the supervisor touches the ring
or consumes input. The worker still shares the app's pixel and ring mappings.

The focused work loan requires realm input authority and a ready mouse at
activation. Owning pixels is not a grant to observe the seat. Each new SHOW
after hide drains pre-focus input and renews the generation. An old ticket,
hidden window, launcher focus or ended activation cannot poll. Pointer
positions are local physical pixels from the work rectangle's top-left,
without the modal window's title offset. Native chrome and the launcher
shortcut stay with the compositor; neither is an app termination signal.
When an exclusive work loan ends outside the desktop loop, teardown dismisses
the launcher after revoking the seat. Otherwise no loop remains to handle
Escape and the next activation cannot acquire a window. A new launch still
requires its own surface and focus grants.

* **Surface (object 5).** DAMAGE `[5,2,0,(width<<16)|height]` marks the full
  image exactly once. COMMIT `[5,3,0,0]` requires that damage. While the guest
  is stopped, the compositor draws native chrome and copies only the image
  through its normal clip. It drops its frame-list reference before resuming.
  DESTROY `[5,4,0,0]` needs no damage. An invalid frame is not presented.
* **Seat (object 4).** ENTER `[4,0,0,xy]`, LEAVE `[4,1,0,0]`, MOTION
  `[4,2,ticks,xy]`, BUTTON `[4,3,ticks,(state<<32)|button]`, KEYBOARD
  `[4,4,ticks,(1<<32)|key]`. `xy=(x<<32)|y`, in content-local pixels from
  the top left: the modal starts at `(101,128)` and the work seat at the
  output's physical work origin.
  BUTTON uses the last ENTER or MOTION position. Button 1 is left and 2 is
  right. State 1 means pressed and 0 means released. When both buttons have
  pending events, the supervisor sends the left event first. Each release
  requires a press of the same button inside the content since the last
  ENTER. LEAVE clears both press records. No outside position or click is
  delivered. Keys are normalized ASCII/control key-downs, not evdev codes
  or key-up events.
  The supervisor polls PS/2 only for the live, visible, focused surface after
  checking both endpoint capabilities. Native close/minimize withdraw focus;
  a later poll or submit is denied even while the guest is still executing.
* **Release.** DESTROY unmaps the ring and **all** pixel frames before it
  returns; do not touch either mapping afterward. Normal process return and
  hardware fault do the same cleanup for a remaining loan. The supervisor
  returns frames to the allocator, keeps the empty endpoint for its reusable
  Darwin domain, and issues a new generation on relaunch. This is synchronous
  single-owner delivery, not a scheduled window server or SCI seat service.

Run `IN=/path/to/in bash fixtures/darwin-spdp/check.sh OUTPUT_DIR`. The
[QEMU check](../fixtures/darwin-spdp/check-qemu.py) retains both bounded pixel
patterns, tests all 280,800 modal pixels, and drives PS/2 motion, button down
and up, a key-triggered commit, Escape and native minimize. It tests a held
seat frame, ignored outside clicks, denied input after focus loss, unmapping
on destroy/exit/fault, zeroed relaunch and stable heap consumption. A denied
launch over an occupied native desktop leaves its scanout unchanged. This
fixture tests the loan, not rendering of AppKit controls or Spectacle startup.

### Phase B (remaining work)
- Generalize the fixed launch-bound path to other surface sizes and multiple
  owners without exposing the supervisor registration API.
- Input routing: seat events (SPDP) published from the input component back to
  the client that owns the focused surface.
- A real SCI client component (`.in`) that creates a surface, animates a test
  pattern, and drains seat input — the first component-owned window.

### Phase C (deferred)
- Move decorations (title bars, taskbar) out of the compositor into a decorator
  client; compositor becomes a pure surface blender + damage scheduler.
- Replace the kernel-linked `comp-*` window manager with the SPDP surface
  server once the SCI path is proven (mirrors `display-standalone.in`).

## Why channels + shared pages (not new IPC)

- `chan-send`/`chan-recv` already provide bounded, typed, blocking message
  transport with a `chan-count` non-blocking poll used by the dsp loop.
- `domain-create-shared-page` already exports physical memory between two
  domains at chosen virtual addresses; a surface is just a shared buffer the
  compositor reads at blit time.
- Both are capability-governed: a client must hold the channel and the
  shared-page grant, so the split does not introduce an unchecked path.

## Open questions

- **Tearing / pacing**: clients should get a frame callback (SPDP event) so
  they don't write while the compositor blits. Define `SPDP-FRAME-CALLBACK`
  before Phase B.
- **Damage ownership**: the client declares damage; the compositor must still
  clip it to the surface bounds and the pool size (defense in depth, see the
  `dsp-composite` bounds fix).
- **Standalone server location**: keep `dsp-run` in-kernel, or move it into
  `display-standalone.in` (a real SCI component) and fix its wakeup (a PIT-
  driven poll instead of `hlt()`)? Prefer the SCI component, which also
  removes the preempt-stop freeze.

### Packaged desktop input

The standard image installs IRQ1 and IRQ12 gates. Only the running packaged
desktop can open the seat. The PS/2 driver saves the PIC masks, enables both
lines and their cascade, and queues keyboard and mouse bytes in one private
256-entry ring. The standard desktop hub allocates it once. No client maps a
new page or receives a pointer. The boot CPU serializes capture and dequeue
with interrupts masked. When the ring fills, the driver leaves unread bytes
on the device and retries after dequeue without waiting for another edge.

The desktop decodes samples and applies focus on its next input pass. It
restores the masks on exit through the driver, which discards the old queue
on reopening. The shell and the separate Input SCI proofs still poll. This
does not schedule the Input SCI or grant windows global input access.

When a modern VirtIO input device advertises both Enter and A, the seat
owner can also read its 64-entry event queue. The driver uses the same PCI
transport as the GPU with separate mappings and DMA storage. It validates
completion lengths and descriptor bounds before reading an event. Each pass
consumes at most 64 records, including synchronization events. The desktop
decodes extended keys without consuming an unfinished PS/2 prefix. Closing
the seat resets the device before queue reuse. A reset timeout disables bus
mastering and prevents reopening that device until reboot.

### Retained input service prerequisite

`python3 scripts/check-input-sci.py --in /path/to/in` builds the existing Input
component with synchronous `input-poll-entry`, loads it once, and drives actual PS/2
keys through repeated synchronous entries. `input sci` is the dedicated kernel
proof command; Escape returns to the shell. The existing asynchronous
`input-entry` still initializes and polls with interrupt wakeup for normal boot.
The first entry retains the existing hardware initialization waits; subsequent
poll steps are bounded and retain keyboard modifier/mouse-button state. Its one-word ring keeps the existing input ABI (producer head, consumer
tail), with captured header validation and drop-on-full behavior. This is distinct
from the four-word SPDP ring and does not deliver seat events to an app.

Only the kernel proof admits the known input artifact at its fixed load base to
unit-one reentry. Every new load resets the private role to SPDP; ordinary
`sci-resume-sync` rejects an admitted input instance. Shared resume validation
still checks live domain/capability/code provenance, a drained valid ring,
descriptor reconstruction and domain restoration. Reentry allocates nothing.
The QEMU gate checks five keys exactly once (including Ctrl release), one domain
and stable page/allocation counters. The isolated three-profile resume gate also
covers malformed headers, empty/full/wrap behavior and SPDP-role rejection.
This is one retained input service, not an app input endpoint, scheduler,
multi-client authority or authenticated seat routing.

### Two-endpoint keyboard-to-client proof

`python3 scripts/check-spdp-input.py --in /path/to/in` builds a separate
`fixtures/spdp-input/client.in` plus the existing bounded subsequent input poll.
The dedicated `input app` kernel command retains exactly two private snapshots as
flat `SciProofSnapshot` records with named fields and static storage:
one input domain/word ring and one client domain/frame ring/pixel grant. Named
kernel operations capture those known roles; every helper checks domain zero
before snapshot selection/access. The ordinary current-record API remains and
ordinary SPDP resume still rejects pending frames. Replacement and failures
that return to the kernel domain retire the relevant snapshot. Its pages
remain live until the shell leaves the poll loop.

The existing keyboard SEAT opcode now specifies four words:
`[SPDP-OBJ-SEAT, SPDP-SEAT-KEYBOARD-KEY, kernel ticks, key | (state << 32)]`.
The low 32 bits are the input service's normalized ASCII/control code; the high
32 bits are state (0 released, 1 pressed). This proof routes actual KEY_DOWN
only; it does not invent release events or claim evdev keycodes, IME or a
modifier/repeat stream. The input word ring retains its distinct producer-head,
consumer-tail orientation.

Delivery is explicitly synchronous and half duplex. The kernel validates the
client ring drained, publishes one complete seat frame, rebuilds its writable
descriptor and invokes that retained client. The client consumes exactly that
frame before writing its pixels and publishing three rendering response frames
(or two teardown frames for the fixed proof's Escape close). The kernel validates the expected consumed head and the complete response header/count
before dispatch/composite. Failed consumption, malformed metadata or failed entry
retires the client snapshot when the kernel domain is restored: no composite or
replay. If restoration itself fails, helpers reject further calls in the guest
domain without writing private snapshot state. After explicit kernel recovery,
the still-pending exchange is refused and retired without another invocation;
this proof provides no general domain-fault recovery mechanism. No generic
pending-ring selector or new transport/endpoint is exposed to the guest.

This fixed proof filters keys other than `a`, `b` and Escape; it is not general
keyboard routing. Actual QEMU keys `a` then `b` produce distinct asymmetric
64x16 client-written pixel patterns. Screenshots verify every surface pixel,
blue bounds and the all-blue region after close. Empty
polls/key releases do not trigger another delivery. Actual Escape is delivered
as one seat key: the client sends the existing surface/pool destroy messages.
After validating both replies, the kernel verifies dead surface/detached pool,
composites blue, retires its app snapshot in domain zero and checks a later
delivery refuses without changing the drained ring or counters. Two distinct
domain/ring identities, the trusted pixel grant and allocation counters stay
fixed from setup through this check. The three-profile `check-sci-seat.py`
gate exercises the actual snapshot/delivery code with guest-domain, stale-cap,
dead-domain, pending/malformed-ring, no-consume, overconsume and no-replay controls.
The old pixel proof and one-service input proof remain separate regressions.
This is one fixed client recipient, not a focus manager, app isolation boundary,
scheduler, authenticated multi-client seat or complete desktop environment.

### The poll loop owns the retained endpoints

For `input app` and `input sci`, returning from an entry suspends the endpoint.
When the loop ends in domain zero, the shell detaches the borrowed pixel pool
and releases the client before the input service. A refused second launch also
unwinds the first. The shell retires each new catalog handle, withdraws the
snapshot and discards queued words. The runtime revokes its private grant,
returns the slot to the runtime pool and releases the descriptor, heap, ring,
optional pixel frame and page tables. The compositor reuses its fixed tables.
The loader keeps the [SCI images](../sci-schema.md) and provider registry intact.

These CPL0 clones copy already split page tables before mapping their own
frames. The loader restores the root's shared-page mappings and realm link
when the initial entry returns. The kernel then uses physical ring and pixel
addresses. The separate `dsp sci` instance stays live across repeated destroy
requests.

`check-spdp-input.py` leaves two grants and two domains available in QEMU.
It interleaves five complete sessions with four aborts. A duplicate `a`
terminates the producer with damage queued. An initial `b` leaves the seat
key unread. Early Escape cancels the session with an empty client ring.
The shell discards pending frames without dispatch, detaches the loan and
repaints before returning its backing. The gate checks every pixel of the
cleared rectangle and the fresh gray surface on each relaunch.

With one domain left, the client launch fails twice. The gate then runs
`input sci` in that slot and verifies a preexisting root mapping.
After warmup, the checkpoint version, grant count and unallocated heap bytes
must stay fixed. The object counter advances once per attempted activation,
including a client refused at domain creation.

## Bounded two-client session (2026-10-24)

`components/gui-clients.in` extends the synchronous integration path with two
kernel-owned retained SCI instance records and generation tokens. The manager
accepts only a fixed local surface0/pool0 protocol, validates the complete reply
batch before dispatch and translates it to the instance's compositor surface and
pool. Guests receive no record pointer, arbitrary ring selector or compositor
pool allocation authority. Keyboard delivery requires the focused token; pointer
button hit testing changes focus and delivers one typed seat frame.

The loader allocates/maps each client's pixel and ring pages. The client writes
its pixel page while synchronously executing, consumes one event and returns a
complete bounded attach/damage/commit batch; the compositor reads only after
return and validation. This single-flight ownership rule has no asynchronous
buffer-release fence. Close retires the exact runtime generation, withdraws its
token/routing, drains its owned exchange and detaches/composites the surface/pool
before releasing owned backing. The manager is kernel-linked
and clients use existing CPL0 clone domains, so this proves neither hostile-code
hardware isolation nor general multi-client SPDP authorization. Foreign GUI
applications remain a separate protected process/adapter milestone.

`scripts/check-gui-clients.py` builds a temporary root around
`fixtures/gui-clients/session.in`, input SCI and two independently emitted client
SCI images. Its acceptance sequence checks every client pixel and its border:
left keyboard render, real PS/2 pointer click focusing/rendering right, right
keyboard render, right Escape close, stale-token refusal and surviving left
keyboard render. It also checks guest-context and stale-capability refusal, unfocused input
refusal, complete malformed batch
refusal before compositor changes and stable post-initialization allocation
counters. This fixture is a native integration workload, not an upstream GUI app.
The original single-client SPDP/input tests remain independent regressions.

Initial execution exposed shared leaf page tables in `create-shared-domain-pml4`:
a later loader mapping could replace an earlier client's ring mapping. Clones now
copy present non-huge leaf PTs into individually owned frames, preserving flags;
large identity leaves remain copied values. The runtime's explicit clone-owned
ledger now releases those private table frames without freeing borrowed identity
mappings.

Fresh local execution with source-built Inauguration 0.9.322 passed the full
three-SCI QEMU sequence, including genuine pointer focus and exact pixels after
all five interactions. The unchanged `check-sci-seat.py` also passed default,
lean and harden guard profiles. Artifacts, compiler/source hashes, serial log and
six full-resolution screenshots are retained under the selected build directory
(default `/tmp/space-gui-clients`). This native fixture checkpoint does not
complete the real-application GUI corpus in the full compatibility goal.

### Useful bounded native GUI applications

`components/app-gui-calc.in` and `components/app-gui-editor.in` build independent
SCI applications with named memory/display declarations. `gui-widget.in` imports
the existing `font.in` assets and glyph lookup into each SCI image, allocates font
state in its own heap and writes only its granted pixel page. It introduces no
new font parser or shaper. The calculator accepts an eight-character single
binary integer expression with `+`, `-`, `*` or `/`, computes on Enter and renders
its answer or a bounded error. The editor accepts eight printable characters and
Backspace; it now declares a separate fixed-file storage capability for Ctrl-S
and startup reopen. These are small native apps, with no full notes application,
foreign application or CPL3 isolation claim.

`scripts/pack-gui-sci.py` has an explicit two-identity policy, validating exact
`GuiMemory(map)` / `GuiDisplay(present)` metadata and the editor's explicit
`GuiNoteFile(read, write)` authority before SCI ordinal/envelope translation. Unknown identities, entry points, interfaces,
operations and mismatched export metadata are negative packaging cases.

`scripts/check-gui-apps.py` uses a separate temporary-root orchestration; it keeps
the synthetic retained-client checker unchanged. Its real PS/2 scenario enters
`6*7`, checks exact existing-font glyph pixels for `42`, clicks the other SCI
surface, edits/backspaces a field to `notes`, checks calculator pixels remain
unchanged, closes the editor, refuses its token, then computes `6*8` → `48` in the
surviving calculator. It then checks `1/0` renders `err` and the same instance
recovers to compute `6+7` → `13`. Every client pixel and border is compared with the glyph
assets, while domain/capability/allocation counters stay stable after setup.

The workflow exposed missing Shift normalization in input SCI. Kernel and SCI
PS/2 decoders now reuse `protocol/keyboard.in`: separate left/right Shift bits,
shifted US punctuation, Caps Lock letters with repeat-make suppression, and
existing Ctrl-letter normalization. Releasing one Shift keeps the other active;
releasing both restores unshifted input. The launcher gate executes both actual
decoders under default/lean/harden with those sequences. Normalized key-down
routing still does not provide raw key releases, repeat policy, right-Ctrl/Alt,
IME or general keyboard-layout support.

### Retained buffer retirement and reclaim boundary

The private runtime catalog owns each retained instance through a generation
handle bound to its exact component ID, private capability, domain and ledger.
GUI records capture that handle alongside the physical endpoint snapshot.
Before event publication, the manager checks that the handle still identifies
that exact entry/capinfo/ring/pixel owner. Resume establishes the instance's
allocator and domain context. Retire prevents further entry; the GUI then
withdraws token/focus routing, drains/discards the owned ring and removes every
surface/pool consumer before release. In-flight writes finish when synchronous
entry returns; no compositor read overlaps it. Failed exchanges use the same
one-way fence. Closed endpoints are never dereferenced after release.

The loader records private image/import copies, heap frames, ring/pixel frames
and explicitly clone-owned tables. Kernel ring/pixel aliases and the temporary
root-realm edge are restored immediately after initial activation, before
publishing the handle; teardown cannot later restore a freed predecessor's
alias. The empty CPL3-tree teardown remains inapplicable to identity-map clones.
Only the explicit ledger's private frames are released. This remains trusted
CPL0 lifecycle management, not termination of hostile native code.

`check-gui-lifecycle.py --observe` instruments product entry/close calls in a
temporary root and requires more than128 sessions with stable resource counts,
actual backing release, stale-generation/canary/new-client refusal, wrong-owner
and guest denial, and no kernel alias referencing a free frame. Its ordinary
mode tests the unchanged distributable image separately. See the
[lifetime plan](plans/2026-10-24-retained-gui-lifetime.md) for the recorded
19-session capacity baseline and ownership contract.

### Standard-image session integration

The ordinary standard image now packages explicit optional GUI kinds20/21/22.
The full shell's `gui apps` action delegates to `components/gui-session.in`; no
fixture source is imported into the kernel and no foreign application code lives
in the shell. This service launches input/calculator/editor from the boot-image
registry through explicit `sci-load-retained-component` activation, routes pointer/Tab focus and keyboard events, and runs until both apps
are closed. It preserves the surviving client after one closes. Reopening clears
only fully released manager records, reuses its tables/event scratch and mints
fresh GUI/runtime tokens. The input instance is fenced and released after both
clients close. Preflight checks count reusable runtime/domain/private-cap slots;
partial launch and failed exchanges retire already admitted instances.

`check-standard-gui.py` exercises the distributable build, including same-boot
close/reopen and minimal-image refusal. See [native GUI session usage and limits](native-gui-session.md).
This product entry point is independent of the temporary-root proof orchestration.

### Readable standard application profile

The default standard kinds20/21 now select `GuiWindowCalc`/`GuiWindowEditor`,
with explicit `GuiDisplay(present, window)` declarations and the exact bounded
canvas trailer. The original64×16 named clients remain one-page fixtures;
`GUI_PROFILE=legacy` explicitly builds that profile. Their existing protocol
checks remain separate from the readable application tests.

Each readable client owns288 possibly noncontiguous BGRA pages, mapped into a
contiguous kernel-only view above4GiB. The compositor stores a separate explicit
stride per surface and checks the final sampled byte against the owned pool;
old packed geometry and48-byte surface records keep their original meaning.
The supervisor configures visible dimensions that fit the output and translates
local surface0/pool0 into the same exact generation-owned server records.

Clients paint backgrounds, Sans titles/labels and Mono content/result/status,
with visible focus border/caret and real keyboard/pointer input. Versioned SPDP
surface configure/ACK and seat focus events carry scalar generation/extent/scale
data. The entire response is validated before compositor mutation. Ctrl+G text
size and Ctrl+O output mode preserve content through actual hardware resize;
both shortcuts are visible in the windows. The current trusted CPL0 startup
borrows a48-byte supervisor visual config read-only, copies its scalar fields
and retains no pointer; a protected startup will require an owned bounded copy.

The input service's optional version1 scalar poll argument updates its physical
output bounds and clamps position after shrink; legacy zero preserves the old
descriptor behavior. This fixes real pointer reach beyond the old800×600 range.
Motion updates the visible cursor. Since the compositor already repaints the
entire scene, it does not clear an old cursor rectangle over fresh client pixels.

`check-gui-windows.py` checks all six1024/1280/1920 output and2×/3× text
combinations, exact labels/content/caret/status/hints, both pointer targets,
live resize and close/survivor/reopen. Standard product,129-session ownership and
fiveboot NVMe gates auto-detect the actual artifact profile and keep their
assertions. See [native GUI usage](native-gui-session.md) and the
[readable profile plan](plans/2026-10-24-readable-native-gui.md).


### Native GUI persistence

The editor's exact artifact mask is now52 (memory4, display16, storage32), while
the calculator and synthetic clients remain20. The session explicitly grants the
editor's declared profile; manager admission accepts only those two exact pixel
profiles. No existing client receives storage implicitly. The standard-only
`gui-note-store.in` service exposes a bounded eight-byte `/gui-note.txt` contract
through the existing filesystem facade. Current-domain/capability checks precede
pointer access, filesystem calls and allocation, and a real NVMe backend is
required. `check-gui-persistence.py` drives Ctrl-S with actual PS/2 events and
verifies save/reopen, VM reboot/remount, shortening, empty save, independent
calculator survival and missing-storage-grant refusal without target inode/byte
mutation. See [native GUI usage](native-gui-session.md) for limits and commands.

The standalone display SCI's fill/copy calls now import the existing native CPU
memory contracts explicitly, matching the kernel compositor's wrappers. Its
GUI application action remains unavailable because that artifact has no GUI
supervisor binding; it never imports private kernel launch authority. This
repairs the standalone build closure without changing the ordinary protected
desktop launch policy or creating another renderer. Runtime-component and
legacy Volume checks use an explicit read-only SCI selftest artifact rather
than relying on automatic persistent diagnostic-file writes. See the
[UTC metadata/runtime regression evidence](plans/2026-10-24-native-utc-file-metadata.md).
