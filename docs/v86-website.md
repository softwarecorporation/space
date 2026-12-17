# Space browser demo (v86)

`website/` renders two static pages with Bun, React 19 and [moonshine](https://github.com/softwarecorporation/moonshine).

- `/` shows four 1920×1080 QEMU captures from Space `6d75976c`. The [x86_64 desktop](desktop-shells.md) has 13 windowed apps inside one desktop component. The standard image's 15 `runapp` entries include that component. [SpaciousFS](spaciousfs.md) supports offline encrypted, compressed archives on the host, not those features on live volumes.
- `/console/` alone loads ghostty-web and [v86](https://github.com/copy/v86). It boots a separate i386 kernel with a serial shell and a temporary in-memory filesystem. It has no desktop or SpaciousFS. The guest's bundled `DATA-ABOUT` text still describes an older desktop; use the desktop contract for current names and counts.

## Build

```bash
cd website
bun install
bun run build:kernel   # needs nasm + ../inauguration `in` release
bun run dev
```

`build:kernel` runs `scripts/build-space-v86-32.sh`, which:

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
Website CI builds that source revision, runs the normal website build
and boots the resulting image. It does not change the older compiler pin for the
separate 64-bit desktop gates.

For local builds, check out that compiler revision in `../inauguration` or set
`INAUGURATION_DIR` to its checkout. In the compiler checkout, run
`cargo build --release --manifest-path in-cli/Cargo.toml`.
The website script reuses an existing release binary, so rebuild after changing
compiler revisions. A published compiler release without this fix still refuses
the image. Space retains its protected-mode trampoline and existing kernel.

## Layout

```
src/App.tsx       desktop overview and links to original captures
src/Console.tsx   serial console mount points
src/styles.ts     global CSS
src/document.ts   route artifact + document assembly
src/shell.js      browser entry (bundled to dist/shell.js)
src/build.ts      static build → dist/
src/server.ts     Bun dev/preview server
public/           static assets (desktop captures, fonts, v86 kernel + runtime)
```

## Architecture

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
- Browser test: check `/` at desktop and narrow widths, open a full-size capture,
  then follow **Try the 32-bit shell**. Wait for the serial prompt, type `echo space`,
  check for `space` on its own line and return via the Space link.
- Live site: `https://space.tsc.hk`
