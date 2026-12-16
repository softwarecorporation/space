# XAR reader

- Refuse archives that exceed the [reader limits](README.md) instead of truncating the table of contents. Keep borrowed subdocument handles and strings valid until `xar_close`.
- Build with `scripts/build-darwin-xar.sh` using the pinned Expat, zlib and Mbed TLS repositories. Test the XAR image itself; rebuilding the separate XML or zlib provider does not update its embedded libraries.
