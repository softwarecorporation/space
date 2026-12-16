# Shared SCI code and loader probes

- Check APP-API changes against the importing apps and the loader's export resolution. Shared code executes with the caller's authority. Keep `dyn-bad.in` deliberately invalid.
- Run `scripts/check-user-sci.sh` and `scripts/check-dynamic-modules.sh` with separate build directories. Verify both successful binding and refusal before entry.
