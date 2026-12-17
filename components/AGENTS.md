# Component map

Start with the entry point that runs the code. The six `*-hub.in` files here assemble the standard kernel's import graph. They are not separate SCI processes. Keep shared visual constants in `ui-tokens.in` and implementation in the owning directory.

## Find the running code

- [Desktop](desktop/AGENTS.md) owns the windowed SCI session and its built-in apps. [Display](display/AGENTS.md) owns the framebuffer compositor, SPDP and font rendering. [Text](text/AGENTS.md) supplies shared counting and decoding.
- [Apps](apps/AGENTS.md) contains individual `runapp` programs. [Guests](guests/AGENTS.md) contains their shared API, libraries and loader probes. [Shell](shell/AGENTS.md) owns the boot prompt, commands and diagnostics.
- [Core](core/AGENTS.md) enforces memory, capability and execution boundaries. [Runtime](runtime/AGENTS.md) activates components and manages processes. [Devices](devices/AGENTS.md) owns hardware access outside storage and networking.
- [Storage](storage/AGENTS.md) covers NVMe through SpaciousFS and VFS. [Network](network/AGENTS.md) covers the NIC, stack and protocols.
- [Personalities](personalities/AGENTS.md) owns shared foreign execution, Linux and Windows. [Darwin](darwin/AGENTS.md) owns Mach and Mach-O translation; guest framework implementations live in [services](../services/AGENTS.md).

## Change ownership without changing authority

- Trace imports from both [kernel roots](../kernel/AGENTS.md) or the relevant [build script](../scripts/AGENTS.md). Keep the existing import order, entry names and grants when moving files. Check harnesses that read source fragments and paths assembled from strings.
- Keep mutable state with its owner. For cross-domain buffers, document who allocates, maps, writes, releases and revokes them. Reuse channels and shared pages rather than passing privileged pointers or adding parallel IPC.
- For either desktop, read the [display and text plan](../docs/plans/2026-10-19-display-text-architecture.md) and [surface contract](../docs/compositor-client-split.md). Keep layout independent of rendering, seat dispatch bound to focus and client content separate from decorations. Evaluate mature rendering and shaping infrastructure before adding a parser or compositor.
