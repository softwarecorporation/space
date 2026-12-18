# Site integration tests

- Run `bun test test/site.test.ts` from `website/` separately from builds and previews. Module setup deletes and rebuilds the shared `dist/`.
- Check rendered HTML, mount IDs and served bundle contents here. Put mocked browser behavior in `../src/desktop.test.js`.
- The test handler mirrors `../src/server.ts` rather than importing it. Check routing changes against the running server too. Use port `0` and stop test servers in `finally`.
