# Browser demo

- Run `bun install`, `bun run typecheck` and `bun test` from `website/`. Tests rebuild `dist/`, not the guest kernel.
- Use `bun run dev` for a fresh guest or `bun run build` for the static site. `start` and `preview` reuse the existing guest assets.
- Verify both guests in a browser: switch from Orbit to Alpenglowed at `/` and run a serial command at `/console/`. See [the v86 contract](../docs/v86-website.md).
