# Security.framework SDK clients

## SHA-1 digest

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

## Authorization Services

`authorization.macho` checks the Space guest provider's no-rights contract. It
imports four functions from Security and only `puts` and `dyld_stub_binder`
from libSystem. It does not import or implement a helper tool.

| Failure exit | Expected behavior |
| ---: | --- |
| 1–2 | Two calls to `AuthorizationCreate` with no rights or environment return distinct, non-null references. |
| 3 | `AuthorizationCopyRights` with an explicit zero-item set and no output succeeds. |
| 4 | Requesting `system.privilege.admin` with both extend and interaction flags returns `errAuthorizationDenied` and clears the rights output. |
| 5 | `AuthorizationExecuteWithPrivileges` for `/usr/bin/true` returns `errAuthorizationDenied` and clears the pipe output. |
| 6–8 | Freeing the first reference succeeds. Its next empty query returns `errAuthorizationInvalidRef`; the second reference's query still succeeds. |
| 9–10 | Freeing the second reference succeeds; freeing it again returns `errAuthorizationInvalidRef`. |
| 11 | `puts` must write `Security Authorization: PASS`. |

Both denial checks start with non-null output pointers. The stale-reference
checks happen before any new allocation; they do not test identity after reuse.

## Rebuild

Use Clang/LLD 19.1.7 and the [macOS 10.12 sparse SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repo root:

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-security/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/security-digest"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/security-digest/digest.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/security-digest/authorization.macho"
```

The rebuild compares both x86_64 PIEs byte-for-byte against the fixtures:

| Binary | Bytes | SHA-256 |
| --- | ---: | --- |
| `digest.macho` | 13,632 | `6d3ae3d27d896bd0b2ab06d9b6a50f66309e279cc84b8bcde2856b8777a55439` |
| `authorization.macho` | 12,880 | `a1cb6999995c577e6abc40b2f1031ff6945930cac90ab57fa18b2eedf9a035de` |

Digest client's imports:

| Ordinal | Library | Bound symbols |
| ---: | --- | --- |
| 1 | Security | `_kSecDigestSHA1`, `_kSecTransformInputAttributeName` (data); `_SecDigestTransformCreate`, `_SecTransformSetAttribute`, `_SecTransformExecute` |
| 2 | CoreFoundation | `_CFDataCreate`, `_CFDataGetBytePtr`, `_CFDataGetLength`, `_CFDataGetTypeID`, `_CFGetTypeID`, `_CFRelease` |
| 3 | libSystem | `_puts`, `dyld_stub_binder` |
| 4 | libobjc | `_objc_msgSend`, `_objc_lookUpClass` |

## Guest transcript check

With a Space boot kernel and the pinned Mbed TLS source available, run the
guest gate from the repository root, using a separate output directory:

```bash
KERNEL_BIN=/path/to/kernel.bin MBEDTLS_DIR=/path/to/mbedtls \
  BUILD_DIR="$PWD/target/security-foreign-gate" bash scripts/check-foreign-syscalls.sh
```

The gate compares the complete interactive authorization transcript from the
first command through `halt`: two launches, each printing `Security
Authorization: PASS` followed by `darwin: process exit 0`.
