# Space repository map

Space is an OS built around **components, capabilities, objects and an execution graph**. Read the guide for the directory you change. Parent rules apply below it. Keep shared rules here, subsystem decisions in the nearest `AGENTS.md`, and detailed contracts in the documents they link to.

## Where to start

- [Boot](boot/AGENTS.md) hands the CPU to the [kernel roots](kernel/AGENTS.md). Follow their imports through the [component map](components/AGENTS.md) for hardware, runtime, storage, networking, shell and application code.
- Author views in [Crepuscularity](ui/AGENTS.md). For window behavior, start in [the SCI desktop](components/desktop/AGENTS.md). For pixels, scaling or seat routing, start in [display](components/display/AGENTS.md). [Assets](assets/AGENTS.md) holds font inputs.
- [Protocol](protocol/AGENTS.md) defines shared layouts. [Services](services/AGENTS.md) provides native adapters and guest libraries. [Fixtures](fixtures/AGENTS.md) supplies executable test inputs, separate from [ABI translation](components/personalities/AGENTS.md).
- [Scripts](scripts/AGENTS.md) builds images and runs checks. [Orb setup](.agents/AGENTS.md) prepares the toolchain. [GitHub](.github/AGENTS.md) and [CI](.github/workflows/AGENTS.md) set the runner, compiler pins and gate order.
- [Website](website/AGENTS.md) owns the browser demo. [Docs](docs/AGENTS.md) records current contracts and [dated plans](docs/plans/AGENTS.md) preserve decisions and historical results.

## Preserve the native boundaries

- Read [architecture.md](architecture.md) and the affected contract before changing ownership. Keep policy in `.in` components with small typed interfaces. Reserve assembly for CPU entry, traps, register handoff and instructions the language cannot express. Keep Unix semantics at the compatibility edge. Boot the native model first.
- Follow [sci-schema.md](sci-schema.md) for native images. ELF, PE and Mach-O are intermediates or foreign payloads. Distinguish compiler metadata, executable manifests and runtime enforcement. Reject unknown or mismatched authority rather than widening grants. Exercise emitter and loader together, including malformed images, unresolved imports and denied grants before entry.
- A directory, declaration or grant mask does not prove isolation. Kernel-linked services currently run at CPL0 with cloned identity maps. Prove CPL3 mapping, syscall and denial behavior separately. Shared code runs with the caller's authority. The flat registry does not enforce per-symbol capabilities.
- Keep private design material private. Describe Space behavior in its own terms and keep design references out of source, UI and documentation.

## Work across repositories

- Keep Space-specific examples, boot and packaging policy, capability names, wrappers, applications and tests here. [Subspace and Inauguration](docs/plans/2026-10-19-three-repository-architecture.md) are separate repositories. SCI-E has its own loader contract and checks.
- If the language lacks a feature, start with a Space example or plan. Implement generic parsing, Core IR → MIR → native emit/JIT, ABI or artifact support in `../inauguration`. Preserve language error propagation. Do not add a second compiler, LLVM or bytecode substitute, Space-branded targets or a reverse dependency.
- In the compiler checkout run focused tests, then `cargo fmt --check --manifest-path in-cli/Cargo.toml`, `cargo check -q --manifest-path in-cli/Cargo.toml`, `bash scripts/check-target-matrix.sh`, `in update`, `in test --owned-native`, `in test` and `git diff --check` before pushing. Return here and verify the Space artifact.

## Verify and deliver

- Run commands from the repository root unless a local guide says otherwise. Use an explicit source-built compiler. Run focused contract checks and affected QEMU boot, SCI and personality gates. For runtime or desktop work also run the launcher and damage checks. For visual work inspect rendered states and exercise keyboard, pointer, focus, dismissal and actual action effects.
- Trace results to the source, compiler and image. Require QEMU entry into compiled `.in` code for kernel claims and emitted artifacts with loader validation for SCI claims. Retain failing assertions and distinguish baseline failures from regressions.
- Update affected contracts and handoffs with behavior, evidence and the next unverified boundary. Resolve conflicts with source and runtime evidence while preserving the intended architecture. Check links and `git diff --check` even for documentation or examples.
- Always split work into small, focused logical commits. When authorized to push, rebase onto `origin/main`, verify the affected checks and push each coherent commit as it completes.
