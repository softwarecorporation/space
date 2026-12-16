# Activation and lifetime

- Follow the [SCI schema](../../sci-schema.md) and compare the [registry plan](../../docs/plans/2026-09-18-dynamic-nanokernel.md) with `sci-loader.in`. Validate bounds, dependencies and grants before entry. Registry membership alone grants nothing.
- Preserve errors through activation and release acquired resources on refusal and termination. Check import bounds, negative cases, resume and seat provenance with the `scripts/check-sci-*.py` harnesses and boot the linked image with `scripts/check-dynamic-modules.sh`.
