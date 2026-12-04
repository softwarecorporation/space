# Security.framework SHA-1 digest client

Run `digest.macho` with no arguments. Success prints `Security SHA-1: PASS`
followed by LF and exits 0. With Security mapped, the client calls
`objc_lookUpClass` for `NSString` (exit 7 if missing), then for
`SpaceSecurityDigestMissingClass` (exit 8 if found). It sends `length` and
`UTF8String` to each imported Security constant and compares every byte,
including the trailing NUL: `SHA1 Digest` (exit 9) and `INPUT` (exit 10).
The SDK's `NSString.h` supplies the method signatures, but the executable
does not link Foundation or import an NSString class symbol. The positive
lookup therefore tests whether the guest makes Foundation available without
a direct load command, and the negative lookup must return `Nil` even with
gaps between mapped providers.

The client checks two known answers with separate transforms and compares all
20 returned bytes. For `abc`, it explicitly requests digest length 20 as
Sparkle does, rather than selecting the default.

| Input | Requested digest length | Expected SHA-1 (hex) | Failure exit |
| --- | ---: | --- | --- |
| Empty CFData | 0 | `da39a3ee5e6b4b0d3255bfef95601890afd80709` | 1 |
| `abc` (three bytes, no terminator) | 20 | `a9993e364706816aba3e25717850c26c9cd0d89d` | 2 |

Each case sets the input, releases the caller's CFData reference, and creates
another CFData with different contents before executing. The client releases
the transform before checking the result's CFData type, length, and bytes,
then releases the result. It never executes a transform twice.

The negative cases pass `NULL` for the error-out pointer. Exit 3 means the
input attribute name, a CFString but not a digest algorithm, was accepted as
an algorithm. Exit 4 means a fresh SHA-1 transform could not be created for
the input-type check. Exit 5 means it returned a result for a CFString input
(refusal at set or execution is acceptable). Exit 6 means `puts` failed.

## Rebuild

Use Clang/LLD 19.1.7 and the [macOS 10.12 sparse SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repo root:

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-security/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/security-digest"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/security-digest/digest.macho"
```

The rebuild compares the x86_64 PIE byte-for-byte against `digest.macho`
(13,632 bytes; SHA-256 `6d3ae3d27d896bd0b2ab06d9b6a50f66309e279cc84b8bcde2856b8777a55439`).

| Ordinal | Library | Bound symbols |
| ---: | --- | --- |
| 1 | Security | `_kSecDigestSHA1`, `_kSecTransformInputAttributeName` (data); `_SecDigestTransformCreate`, `_SecTransformSetAttribute`, `_SecTransformExecute` |
| 2 | CoreFoundation | `_CFDataCreate`, `_CFDataGetBytePtr`, `_CFDataGetLength`, `_CFDataGetTypeID`, `_CFGetTypeID`, `_CFRelease` |
| 3 | libSystem | `_puts`, `dyld_stub_binder` |
| 4 | libobjc | `_objc_msgSend`, `_objc_lookUpClass` |
