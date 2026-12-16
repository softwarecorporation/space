# Guest providers and services

- For Darwin x86-64 `SPDYLIB1` changes, match export offsets, revision tags and mapping limits to the loader and [provider build list](../scripts/darwin-providers.sh). These flat guest images are not native SCI services.
- Run `bash scripts/check-foreign-syscalls.sh` from the repo root with the affected provider's source variables set. Check for actual guest execution as well as missing-provider refusal. `EXPAT_DIR` selects both XML and XAR, so also set `ZLIB_DIR` and `MBEDTLS_DIR`.
- For `darwin-armv6-*`, use [the ARM1176 runner](../scripts/check-arm1176-macho.py) instead of assuming x86-64 coverage. For Foundation JSON, edit `darwin-foundation-json.inc` around the [vendored parser](darwin-json/README.md).
