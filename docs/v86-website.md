# Space browser desktop (v86_64)

`website/` renders the desktop page with Bun, React 19 and [moonshine](https://github.com/softwarecorporation/moonshine).

`/` boots the packed [x86_64 desktop](desktop-shells.md) in [v86_64](https://github.com/portlandhodl/v86_64/tree/c394574477b57eadfc859f593b4aecb08fa37cb6). Press Tab, type `settings`, press Enter and choose Desktop Shell → Alpenglowed. The same 13 windowed apps, including Terminal, run in both shells. F8 releases the keyboard. Click the desktop to resume. Reloading discards the session and its [SpaciousFS](spaciousfs.md) RAM disk.

Click once to select a file and double-click or press Enter to edit text.
The browser queues keyboard input behind pending PS/2 mouse packets so the
click reaches the guest before the first character. Esc dismisses a search or overlay.

Save with Ctrl+S before using **Shell** or Ctrl+Q. This ends the desktop session
and connects an 80×24 terminal to the same VM's COM1. Try `fetch`, `apps`,
`wc README.md` or `vro notes.txt`. The guest runs Space commands and installed
SCI programs, not GNU Bash. At `space>` choose **Return to Orbit** to start a
fresh desktop without rebooting. Saved files survive this round trip.

## Build

```bash
cd website
bun install
bun run dev   # builds the image with NASM and Inauguration, then starts the server
```

`bun run build:kernel` runs `scripts/build-space-v86.sh`, which calls the native image builder and copies packed `standard.bin` into `public/v64/`. Only the browser copy requests the Multiboot memory map (flag bit 1 and the matching checksum). Without it the guest cannot discover usable RAM. The browser supplies 256 MiB of RAM and 16 MiB of video memory.

At the serial prompt, the browser pauses automatic VGA sampling and sends `desktop orbit host-pointer`. It copies VGA pixels synchronously at `desktop-sci: frame ready` and each complete `desktop-sci: frame done` or `desktop-sci: motion` line. The guest advances shell transitions and signals the final frame with `anim=0`. Sampling on an independent browser timer can expose the wallpaper while Space is still drawing windows. The host draws the cursor, sends settled hover positions and coalesces drag motion between frames. Button presses and releases send their coordinates immediately.

For a 32-bit linear SVGA frame at offset zero, `desktop.js` uploads the visible BGRX bytes from the pinned emulator's `svga_memory` to one WebGL2 texture. The fragment shader flips the rows, exchanges red and blue and sets opaque alpha. This skips v86's Wasm pixel conversion. Space still draws the desktop in software and uploads a full frame per marker. The browser chooses the graphics backend.

The original canvas owns input throughout. If WebGL2 is unavailable, the mode changes or the context is lost, the next completed frame uses v86's 2D adapter. When upgrading v86, check the memory layout against `src/vga.js`, drag a window, switch shells and force context loss with `WEBGL_lose_context` on the overlay. Dismiss the command bar and verify that the same session responds on the original canvas.

To reproduce the vendored emulator, run `sh scripts/rebuild-v64.sh /tmp/space-v64-new` with a new output path and the tool versions listed in the script. It checks both SHA-256 hashes. Keep the notices in `public/v64/LICENSE.txt` with the runtime.

For local builds, check out the [website CI compiler revision](../.github/workflows/ci.yml) in `../inauguration` or set
`INAUGURATION_DIR` to its checkout. In the compiler checkout, run
`cargo build --release --manifest-path in-cli/Cargo.toml`.
The website script reuses an existing release binary, so rebuild after changing compiler revisions.

## Layout

```
src/App.tsx       desktop display and boot status
src/desktop.js    x86_64 boot, keyboard focus and scaled PS/2 input
src/styles.ts     global CSS
src/document.ts   route artifact + document assembly
src/build.ts      static build → dist/
src/server.ts     Bun dev/preview server
public/           only fonts/ and v64/ ship in dist/
```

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

- Website gates: `bun run typecheck` and `bun test`
- Website build: `bun run build` (kernel image + static `dist/`)
- From `website/`, run `python3 ../scripts/check-desktop-shells.py --image dist/v64/standard.bin --out-dir /tmp/space-website-shells` before `bun test` rebuilds `dist/`. QEMU checks the packaged image, both shells and all 13 apps.
- In a browser, check `/` at desktop and narrow widths, switch from Orbit to Alpenglowed in Settings and verify that unknown paths return 404. Keep `404.html` at the root of `dist/` so Pages does not fall back to the desktop.
- Live site: `https://space.tsc.hk`
