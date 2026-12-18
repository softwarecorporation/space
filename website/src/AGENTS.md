# Document and browser shell

- Keep desktop markup and input in `App.tsx` and `desktop.js`, and the i386 console in `Console.tsx` and `shell.js`. Both builds use `document.ts` to select one client per route.
- Change mount IDs together in the markup, shell lookups and `../test/site.test.ts`. Exercise serial input and boot state changes with `bun test src/shell.test.js` from `website/`.
