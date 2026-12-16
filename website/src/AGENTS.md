# Document and browser shell

- Keep static markup in `App.tsx`, head and client entry in `document.ts`, and v86 and Ghostty lifecycle in `shell.js`. Both the static build and Bun server use the document renderer.
- Change mount IDs together in the markup, shell lookups and `../test/site.test.ts`. Exercise serial input and boot state changes with `bun test src/shell.test.js` from `website/`.
