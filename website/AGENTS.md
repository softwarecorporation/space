# Browser demo

- Run `bun install`, `bun run typecheck` and `bun test` from `website/`. Tests rebuild `dist/`, not the guest kernel.
- Use `bun run dev` for a fresh guest or `bun run build` for the static site. `start` and `preview` reuse the existing guest assets.
- Verify boot changes in the browser with a serial command and its response. See [the v86 contract](../docs/v86-website.md); this is not the x86_64 desktop.
