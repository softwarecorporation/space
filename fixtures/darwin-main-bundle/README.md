# Main bundle executable path

Run `main-bundle.macho` unchanged as a standalone executable or package it in
a renamed `.app`. On success it returns 0 and writes only the executable path
reported by Foundation, in UTF-8, followed by LF. Compare stdout with the path
used for that launch; the client takes no arguments.

Exit 1 means `+[NSBundle mainBundle]` was nil or did not return the same object
twice. Exit 2 means the executable path has no nonempty UTF-8 representation.
Exit 3 means `NSString.length` differs from the UTF-16 code-unit count derived
from those bytes. Include a character such as `🚀` in the bundle name to test
that it counts as two units, not one scalar or four bytes. Exit 4 means `puts`
failed.

Use Clang and LLD 19.1.7 with the [AppKit fixture's macOS 10.12 SDK
checkout](../darwin-appkit/README.md#rebuild-and-inspect) at revision
`041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```sh
bash fixtures/darwin-main-bundle/rebuild.sh \
  .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk \
  .amp/in/orb-backup/bundle-foundation-client/rebuilt
```

The script compares the rebuilt executable byte-for-byte with the fixture.
