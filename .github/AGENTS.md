# GitHub integration

Space owns the gate commands in `workflows/ci.yml`. The shared `softwarecorporation/ci-recipes` workflow owns the native runner and compiler build. Check its pinned revision before changing inputs or assuming a tool is installed.

When a gate moves, update its workflow invocation with the move. Check paths from the job's working directory: the native job runs at the repository root and website commands run in `website/`.
