# Darwin guest boundary

- Trace Mach-O parsing in `darwin-macho.in`, linked image binding through `darwin-linked.in` and Mach calls in `darwin-mach.in`. Match guest imports, ordinals and mapping limits to the [providers](../../services/AGENTS.md).
- Check [current coverage](../../docs/personalities.md) and use the relevant `scripts/check-darwin-*` harness. Verify refusal for missing dependencies and cleanup on relaunch. Keep ARM1176 and x86-64 execution evidence separate.
