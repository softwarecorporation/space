# NSDictionary value snapshots and NSMutableDictionary replacement

The SDK-linked client checks both dictionary classes on Space. Its bound
mutable metaclass must equal `objc_getMetaClass("NSMutableDictionary")`.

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
  For both mutable and immutable dictionaries, `allValues` must return a
  non-nil empty array for an empty source. A three-entry source shares one
  probe value between two keys. The caller retains the snapshot, mutates the
  mutable source, releases the source and drains the pool. Enumeration must
  still find the probe twice and the other value once, in any order. The probe
  must remain alive until the caller releases the snapshot, then deallocate.
* `conflict` makes a value's `retain` do a nested lookup and then try to remove
  an entry from the mutable source. Space must print `NSMutableDictionary:
  mutation during value retain` and exit **127** rather than perform the write.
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
PIE is 19,592 bytes; SHA-256:
`85026840c7edf04423e3068482d8f4cb12c51f39c0f46f4bf2a2247250e7529c`.

| Linked library (ordinal) | Imported symbols |
| --- | --- |
| libobjc (1) | `_objc_msgSend`, `_objc_msgSendSuper2`, `_objc_getMetaClass`, `_objc_autoreleasePoolPush`, `_objc_autoreleasePoolPop`, `_objc_enumerationMutation`, `_OBJC_CLASS_$_NSObject`, `_OBJC_METACLASS_$_NSObject`, `__objc_empty_cache` |
| Foundation (2) | None directly |
| CoreFoundation (3) | `_OBJC_CLASS_$_NSDictionary`, `_OBJC_CLASS_$_NSMutableDictionary`, `_OBJC_METACLASS_$_NSMutableDictionary`, `_NSURLIsDirectoryKey`, `___CFConstantStringClassReference`, `_CFDataCreate`, `_CFRelease`, `_CFDataGetLength`, `_CFDataGetBytePtr` |
| libSystem (4) | `_exit`, `_puts`, `_strcmp`, `_write`, `dyld_stub_binder` |
