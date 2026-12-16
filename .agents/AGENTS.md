# Orb lifecycle

Keep installs in `setup` and offline readiness checks in `resume`. Run setup twice from the repository root, then run `.agents/resume` in a fresh login shell.

Test compiler pin changes with a disposable sibling checkout. Only refresh clean, detached sources marked by setup. Preserve developer checkouts and build outputs: Space scripts can reuse a previously built `in` even after the source revision changes.
