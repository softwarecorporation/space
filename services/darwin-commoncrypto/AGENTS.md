# CommonCrypto

- Build the second output of `scripts/build-darwin-security.sh` with `MBEDTLS_DIR` set. Keep SHA-1 state in caller contexts; the guest must work without Security mapped.
- Check both [the incremental client and wrong-ordinal refusal](../../fixtures/darwin-commoncrypto/README.md). The guest imports through libSystem even though CommonCrypto has its own image.
