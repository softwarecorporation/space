# Security.framework

- Keep static code checks within the [documented validation limits](README.md). Reading a signing identity does not establish trust or authorize execution.
- Build with `MBEDTLS_DIR` and pass both Security and CoreFoundation images to `check-image.py`. For `designated.c` changes, also run `check-signing-identity.py` on a host shared build of that file.
