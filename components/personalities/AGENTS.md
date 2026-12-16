# Foreign execution

- Check [executable coverage](../../docs/personalities.md) against the [roadmap](../../docs/personalities-roadmap.md). Keep Linux descriptors and Windows handles at this edge. `foreign-exec.in` must check guest ownership and bounds before accessing native objects.
- Run `scripts/check-personality-abi.sh` and the affected executable harness. Distinguish translator calls from actual foreign instructions and name the tested payload. Darwin-specific translation lives in `../darwin/`.
