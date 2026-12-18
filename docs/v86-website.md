# Space browser demo (v86)

`website/` renders two static pages with Bun, React 19 and [moonshine](https://github.com/softwarecorporation/moonshine).

- `/` boots the packed [x86_64 desktop](desktop-shells.md) in [v86_64](https://github.com/portlandhodl/v86_64/tree/c394574477b57eadfc859f593b4aecb08fa37cb6). Press Tab, type `settings`, press Enter and choose Desktop Shell → Alpenglowed. The same 13 windowed apps run in both shells. F8 releases the keyboard. Click the desktop to resume. Reloading discards the session and its [SpaciousFS](spaciousfs.md) RAM disk.
- `/console/` alone loads ghostty-web and [v86](https://github.com/copy/v86). It boots a separate i386 kernel with a serial shell and a temporary in-memory filesystem. It has no desktop or SpaciousFS. The guest's bundled `DATA-ABOUT` text still describes an older desktop; use the desktop contract for current names and counts.

## Build

```bash
cd website
bun install
bun run build:kernel   # needs nasm + ../inauguration `in` release
bun run dev
```

`build:kernel` builds both guests. `scripts/build-space-v86.sh` calls the native image builder and copies packed `standard.bin` into `public/v64/`. Only the browser copy requests the Multiboot memory map (flag bit 1 and the matching checksum). Without it the guest cannot discover usable RAM. The browser supplies 256 MiB of RAM and 16 MiB of video memory.

At the serial prompt, the browser pauses automatic VGA sampling and sends `desktop orbit host-pointer`. It copies VGA pixels synchronously at `desktop-sci: frame ready` and each `desktop-sci: frame done` line. Sampling on an independent browser timer can expose the wallpaper while Space is still drawing windows. The host draws the cursor, sends settled hover positions and coalesces drag motion between frames. Button presses and releases send their coordinates immediately.

For a 32-bit linear SVGA frame at offset zero, `desktop.js` uploads the visible BGRX bytes from the pinned emulator's `svga_memory` to one WebGL2 texture. The fragment shader flips the rows, exchanges red and blue and sets opaque alpha. This skips v86's Wasm pixel conversion. Space still draws the desktop in software and uploads a full frame per marker. The browser chooses the graphics backend.

The original canvas owns input throughout. If WebGL2 is unavailable, the mode changes or the context is lost, the next completed frame uses v86's 2D adapter. When upgrading v86, check the memory layout against `src/vga.js`, drag a window, switch shells and force context loss with `WEBGL_lose_context` on the overlay. Dismiss the command bar and verify that the same session responds on the original canvas.

To reproduce the vendored emulator, run `sh scripts/rebuild-v64.sh /tmp/space-v64-new` with a new output path and the tool versions listed in the script. It checks both SHA-256 hashes. Keep the notices in `public/v64/LICENSE.txt` with the runtime.

`scripts/build-space-v86-32.sh` builds the separate console:

1. Assembles `boot/multiboot32.asm` (32-bit protected-mode trampoline, no long-mode hop).
2. Compiles `kernel/v86-kernel.in` with `--target-triple i386-unknown-none`.
3. Copies the resulting boot image to `public/v86/space-multiboot.bin`.

### Writable globals and compiler ownership

Issue [#109](https://github.com/softwarecorporation/space/issues/109) records the compiler's
explicit refusal to emit 32-bit boot images containing writable globals. This
kernel uses writable globals for shell, history and editor state; substituting
an older image or the 64-bit desktop kernel does not verify this demo.

Inauguration already relocates bounded 32-bit addresses and loads initialized
data at `0x200000`. Its boot entry point retained an obsolete refusal above that
working path. Merged compiler commit
[`b853baa5`](https://github.com/softwarecorporation/inauguration/commit/b853baa56c49c98316c760694bbc327e28d1b871)
removes the refusal and tests scalar mutation and relocated pointers in real
i386/i686 QEMU boots. Its test oracle distinguishes guest success from QEMU
loader errors and includes corrupt-image, missing-image and wrong-return controls.
Website CI uses `ab0c520c` for both images. It produces the same i386 image as
`b853baa5` and also provides the CPU and memory intrinsics the desktop needs.

For local builds, check out that compiler revision in `../inauguration` or set
`INAUGURATION_DIR` to its checkout. In the compiler checkout, run
`cargo build --release --manifest-path in-cli/Cargo.toml`.
The website script reuses an existing release binary, so rebuild after changing
compiler revisions. A published compiler release without this fix still refuses
the image. Space retains its protected-mode trampoline and existing kernel.

## Layout

```
src/App.tsx       desktop display and boot status
src/desktop.js    x86_64 boot, keyboard focus and scaled PS/2 input
src/Console.tsx   serial console mount points
src/styles.ts     global CSS
src/document.ts   route artifact + document assembly
src/shell.js      browser entry (bundled to dist/shell.js)
src/build.ts      static build → dist/
src/server.ts     Bun dev/preview server
public/           fonts, v64 desktop and v86 console assets
```

## Console architecture

| Piece | Value |
|-------|-------|
| CPU mode | 32-bit protected mode (trampoline in `boot/multiboot32.asm`) |
| Kernel codegen | `i386-unknown-none` via Inauguration |
| Boot image | 4096-byte trampoline + 256-byte SCI header + `.in`-compiled kernel |
| Serial | COM1 (`0x3F8`) shell with `help`, `info`, `ls`, `cat`, `echo`, `write`, `rm`, `touch`, `cp`, `mv`, `mkdir`, and `rmdir` commands |

## Deploy

Cloudflare Pages serves `space.tsc.hk` from the direct-upload project `space`
(`space-2i5.pages.dev`, production branch `main`). A Git push does not publish
the site. Before release, check the account, custom domain and current production
deployment ID in Pages. Record that ID for rollback. After approval, upload the
tested `website/dist/` without rebuilding it:

```bash
cd website
CLOUDFLARE_ACCOUNT_ID="${CLOUDFLARE_ACCOUNT_ID_UNDIVISIBLE:?}" bunx wrangler pages deploy dist --project-name space --branch main --commit-hash "$(git rev-parse HEAD)"
```

Repeat the browser checks below on production. If they fail, open the project's
Deployments tab, select the recorded production deployment, choose **Rollback to
this deployment**, and verify the restored site.

## Verification

- QEMU smoke test: `qemu-system-i386 -kernel public/v86/space-multiboot.bin -m 256M -serial stdio`
- Website gates: `bun run typecheck` and `bun test`
- Website build: `bun run build` (kernel image + static `dist/`)
- Kernel state gate: from the repository root, `python3 scripts/check-v86-shell.py`
  boots the built website image in QEMU and checks persistent command history.
  It does not compile or substitute another image.
- Browser test: check `/` at desktop and narrow widths, switch shells using Settings,
  then open **32-bit shell**. Wait for the serial prompt, type `echo space`,
  check for `space` on its own line and return via the Space link.
- Live site: `https://space.tsc.hk`
