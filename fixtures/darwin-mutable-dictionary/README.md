# NSMutableDictionary: replacement by an equal key

The same `mutable-dictionary.macho` passed `check` on macOS 27.2 and Space.
Its bound metaclass must equal `objc_getMetaClass("NSMutableDictionary")`.

* `check` prints `NSMutableDictionary: PASS` and exits 0 on success. It creates
  two empty dictionaries with `+dictionary`. After inserting a client literal
  key in both, it replaces the left value using the SDK's `NSURLIsDirectoryKey`.
  The client checks that the two NSString addresses differ, that both keys
  retrieve the replacement, and that the left count remains two. Removing the
  key and removing it again (now missing) must preserve the neighboring entry
  and the right dictionary's original value. No enumeration or ordering is assumed.
  The client then replaces 65 CFData values under one key, releasing each caller
  reference and checking the surviving byte. `initWithDictionary:` must retain
  the last value independently when the original entry is removed.
* `unsupported` (the fixture's original mode name) creates a one-entry
  dictionary, sends `allKeys` and checks the result count. Expected
  stdout and exit **90**:

  ```text
  NSMutableDictionary: sending allKeys
  NSMutableDictionary: allKeys returned
  ```

  Space returns the same result. The [dictionary fixture](../darwin-dictionary/)
  also checks key enumeration and snapshot ownership after mutation.
* Missing, extra or unknown arguments exit 64 without output.

## Rebuild and inspect

From the repository root, use Clang/LLD 19.1.7 and the [pinned macOS 10.12
SDK](../darwin-appkit/README.md#rebuild-and-inspect), revision
`041600eda65c6a668f66cb7d56b7d1da3e8bcc93`:

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/mutable-dictionary/fixture
bash fixtures/darwin-mutable-dictionary/rebuild.sh "$sdk" "$out"
sha256sum "$out/mutable-dictionary.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/mutable-dictionary.macho"
```

The script compares the fresh executable with this fixture. The thin x86_64
PIE is 17,960 bytes; SHA-256:
`679018e8df89f8d49f6fd790d3999f736dee94b66e07bdcb134d663c5d17c9dd`.

| Linked library (ordinal) | Imported symbols |
| --- | --- |
| libobjc (1) | `_objc_msgSend`, `_objc_getMetaClass` |
| Foundation (2) | None directly |
| CoreFoundation (3) | `_OBJC_CLASS_$_NSMutableDictionary`, `_OBJC_METACLASS_$_NSMutableDictionary`, `_NSURLIsDirectoryKey`, `___CFConstantStringClassReference`, `_CFDataCreate`, `_CFRelease`, `_CFDataGetLength`, `_CFDataGetBytePtr` |
| libSystem (4) | `_puts`, `_strcmp`, `_write`, `dyld_stub_binder` |
