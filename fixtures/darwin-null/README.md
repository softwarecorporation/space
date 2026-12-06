# NSNull and CFNull

`check` compares the non-nil result of `+[NSNull null]` with a second call and
with `kCFNull` by pointer identity. It checks that neither Boolean singleton
aliases null, that the null and Boolean type IDs differ, and that `CFGetTypeID`
reports the corresponding ID for each object. It assumes no particular ID
number or retain count.

`-retain`, `-copy`, and `CFRetain` must all return the null singleton. The
client stores the copy in an immutable dictionary, balances the three owned
references, and checks that the stored key still returns the singleton while
a missing key returns `nil`.

## macOS and Space results

* `check`: the included Mach-O printed `NSNull: PASS` and exited **0** on
  macOS 27.2 and Space under QEMU.
* `unsupported`: send `+[NSNull supportsSecureCoding]`. The SDK declares that
  `NSNull` conforms to `NSSecureCoding`; macOS returned `YES`.
  No coder or archive is created. Native stdout (exit **90**):

  ```text
  NSNull: sending supportsSecureCoding
  NSNull: supportsSecureCoding returned YES
  ```

  Space printed only the first line and stopped the guest with exit **127**
  at the unsupported selector.
* Missing, extra, or unknown arguments: empty stdout, exit **64**.

Every output line ends in LF.

## Rebuild and inspect

From the repository root, with Clang/LLD 19.1.7 and the local [10.12
SDK](../darwin-appkit/README.md#rebuild-and-inspect) at revision
`041600eda65c6a668f66cb7d56b7d1da3e8bcc93`:

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/null/fixture/rebuild
bash fixtures/darwin-null/rebuild.sh "$sdk" "$out"
sha256sum "$out/null.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/null.macho"
```

The script compares its output byte-for-byte with the included x86_64 PIE
(13,872 bytes; SHA-256 `ff92d203db48a315dfd8b2c1dd744d441baeeaf1f9c463c00ea8707e16f719d9`).

| Ordinal | Dylib | Imported symbols |
| --- | --- | --- |
| 1 | libobjc | `_objc_msgSend` |
| 2 | Foundation | None directly |
| 3 | CoreFoundation | `_OBJC_CLASS_$_NSNull`, `_OBJC_CLASS_$_NSDictionary`, `___CFConstantStringClassReference`, `_kCFNull`, `_kCFBooleanTrue`, `_kCFBooleanFalse`, `_CFNullGetTypeID`, `_CFBooleanGetTypeID`, `_CFGetTypeID`, `_CFRetain`, `_CFRelease` |
| 4 | libSystem | `dyld_stub_binder`, `_puts`, `_write`, `_strcmp` |
