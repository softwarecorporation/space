# Kernel roots

- `kernel-root.in` wires the standard system through the [component hubs](../components/AGENTS.md). `kernel-root-minimal.in` lists a smaller graph explicitly. Keep the minimal image independent of the standard display, NVMe and network drivers. `v86-kernel.in` is a separate browser target.
- Limit trusted code to hardware enforcement, page tables, interrupt and context entry, capabilities and minimal execution and IPC. Existing imports are boot scaffolding. Put new policy in the owner and preserve boot while extracting contracts.
- Run `scripts/check-architecture-boundaries.sh` and `scripts/check-image-variants.sh`. Compare startup and command results on both images against the [integration plan](../docs/plans/2026-10-16-working-os.md), not an old run log.
