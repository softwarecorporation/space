# Main bundle executable path

Run `main-bundle.macho` unchanged as a standalone executable or package it in
a renamed `.app`. On success it returns 0 and writes only the executable path
reported by Foundation, in UTF-8, followed by LF. Compare stdout with the path
used for that launch; no argument is needed. The client captures the local
`NSBundle *` in a Block. It copies the Block, invokes the copy to obtain
`executablePath`, then releases the copy. The path does not come from `argv[0]`.

Exit 1 means `+[NSBundle mainBundle]` was nil or did not return the same object
twice. Exit 2 means the executable path has no nonempty UTF-8 representation.
Exit 3 means `NSString.length` differs from the UTF-16 code-unit count derived
from those bytes. Include a character such as `🚀` in the bundle name to test
that it counts as two units, not one scalar or four bytes. Exit 4 means `puts`
failed; exit 5 means `Block_copy` returned null. Exit 9 means the main bundle's
`isEqualTo:` rejected itself or accepted `nil`.

On Space, `darwinrun alias --space-owned` tests an allocated `NSBundle`
subclass separately. Exit 10 means the main bundle compared equal to this
distinct object. In the reverse direction, the subclass overrides `isEqual:`
to record its argument and return `YES`. Exit 11 means inherited `isEqualTo:`
did not pass the main bundle to that override or did not return true.

The subclass also overrides `dealloc` to count calls and invoke `super`.
The client retains the new object, releases it once
without deallocation, then releases it again and requires exactly one
deallocation. Success prints `allocated bundle deallocated`; exits 6–8
identify allocation/retain, premature deallocation and missing final
deallocation, respectively. This checks inherited ownership, not native
macOS bundle caching or path-based initialization.

Use Clang and LLD 19.1.7 with the [AppKit fixture's macOS 10.12 SDK
checkout](../darwin-appkit/README.md#rebuild-and-inspect) at revision
`041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```sh
bash fixtures/darwin-main-bundle/rebuild.sh \
  .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk \
  .amp/in/orb-backup/bundle-foundation-client/rebuilt
```

The script compares the rebuilt executable byte-for-byte with the fixture.
Inspect its imports with `llvm-objdump-19 --macho --dylibs-used --bind
--lazy-bind`. The bundle class and metaclass bind to Foundation, the root
metaclass and message sends to libobjc, and the Blocks functions and stack
Block class to libSystem. There is no CoreFoundation load command.
