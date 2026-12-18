# Browser demo

- Run `bun install`, `bun run typecheck` and `bun test` from `website/`. Tests rebuild `dist/`, not the guest kernel.
- Use `bun run dev` for a fresh guest or `bun run build` for the static site. `start` and `preview` reuse the existing guest assets.
- Verify the x86_64 desktop in a browser: boot Orbit at `/` and switch to Alpenglowed in Settings. See [the v86 contract](../docs/v86-website.md).
