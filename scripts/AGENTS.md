# Builds and checks

- Use [CI](../.github/workflows/ci.yml) for exact arguments and pins. Set `INAUGURATION_DIR` to the source checkout and `IN` to its absolute `in-cli/target/release/in`. Some scripts resolve the checkout even with `IN` set. Without either, the resolver can fall back to a published crate.
- Use separate `BUILD_DIR` values for concurrent gates. Unset `KERNEL_BIN` when validating a rebuild. For reuse, match the exact source and compiler and distinguish a kernel from a packed `standard.bin` containing apps.
- `bash scripts/check-image-variants.sh` builds and boots both variants. `check-all.sh` runs a smaller smoke set. For loader changes pair `check-sci-contract.sh` with executable denial cases. For the desktop run `bash scripts/check-desktop-damage.sh` and `python3 scripts/check-desktop-launcher.py --in "$IN" --build-dir "$BUILD_DIR/launcher"` plus the [SCI shell gate](../components/desktop/AGENTS.md).
- When moving a source, check direct imports, packers, generated harness strings, file lists and globs. Compare the packed images before and after a path-only move with the same compiler and inputs.
