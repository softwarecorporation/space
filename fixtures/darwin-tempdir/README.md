# Private temporary directories

`tempdir.macho` is a cross-build of `tempdir.c` for Space's linked Darwin
personality. It imports only libSystem. No SDK files are distributed.

Package the executable in `Tempdir.app/Contents/MacOS/` so the `mkdtemp`
probe inside that directory tests a real read-only bundle parent (`EROFS`).
With RDRAND enabled, run `darwinrun tempdir` twice in one boot. Each run
checks two distinct mode-0700 directories, duplicate creation, nested file
I/O, rejected removals, cleanup and traversal refusal. It leaves
`/tmp/tempdir-reset` behind so the next activation must start with fresh
scratch storage. Expect only `tempdir: PASS` and exit zero per run.

Without RDRAND, run `darwinrun tempdir n`. It requires `mkdtemp` to fail
with `EIO` before printing `tempdir: no RNG` and exiting zero.

## Rebuild and inspect

Use Debian Clang/LLD 19.1.7 and the [macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check)
at `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the Space repository root:

```sh
work=.amp/in/orb-backup
bash fixtures/darwin-tempdir/rebuild.sh "$work/apple-cli/apple-sdks/MacOSX10.12.sdk" "$work/tempdir-client"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/tempdir-client/tempdir.macho"
```

The script compares the rebuilt x86_64 PIE byte-for-byte with the fixture
(SHA-256 `afcb5e9a4109cd32b517cada50e34d6b2886424162fef21fc48422eed6f6f56a`).
