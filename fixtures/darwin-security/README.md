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

## Designated requirement bytes

`code-requirement.macho` reads signing metadata for a Mach-O at an absolute
`PATH`. It never runs or modifies that executable and makes no trust decision.
Each successful invocation prints one line and exits 0:

| Arguments | Expected result | Success line |
| --- | --- | --- |
| `signed PATH EXPECTED` | `SecRequirementCopyData` returns exactly the bytes of the independent binary requirement at `EXPECTED`. The client reads the file through `open`/`read` and requires EOF after the last matching byte. | `Security code requirement signed: PASS` |
| `unsigned PATH` | Static-code creation succeeds; `SecCodeCopyDesignatedRequirement` returns `errSecCSUnsigned` and leaves its non-null output sentinel unchanged. | `Security code requirement unsigned: PASS` |
| `missing PATH` | `SecStaticCodeCreateWithPath` returns a non-success status and leaves its non-null output sentinel unchanged. | `Security code requirement missing: PASS` |

The client creates an NSString from the path bytes and retains the factory
file URL. It drains the convenience objects on macOS (Space does not expose
`NSAutoreleasePool`) and releases its URL reference immediately after static-code
creation. On the signed path, it releases the static code before querying the
requirement, then releases the requirement before reading the data. Each Security
object must retain its identity across `CFRetain` and remain usable after balancing
that retain. The two Security type IDs must be nonzero, distinct from each other
and from CFData's, and must match the objects' `CFGetTypeID` values.

Exit 64 means incorrect arguments. Exits 1–3 indicate a URL/static-code creation
or output error, 4 a static-code type or retain error, 5 a wrong unsigned result,
6 a requirement copy/type/retain error, 7 a data copy/type error, 8 a read or
comparison failure, and 9 a failed `puts`.

### Prepare the explicitly signed resource on macOS

Use the repo-built `authorization.macho` as the unsigned control. Sign only a
**copy** of it, with an explicit designated requirement; LLD's bare ad hoc
signature does not embed this requirement. The expected file is a standalone
requirement compiled separately with `csreq`, not extracted by the client or
read back from the signature. From the repository root on a Mac:

```bash
fixture="$PWD/fixtures/darwin-security"
mkdir -p .amp/in/orb-backup
work=$(mktemp -d "$PWD/.amp/in/orb-backup/code-requirement.XXXXXX")
cp "$fixture/authorization.macho" "$work/TestCode"
codesign -s - -f --timestamp=none --identifier org.space.RequirementProbe \
    -r '=designated => identifier "org.space.RequirementProbe"' "$work/TestCode"
csreq -r '=identifier "org.space.RequirementProbe"' -b "$work/TestDR"
"$fixture/code-requirement.macho" signed "$work/TestCode" "$work/TestDR"
"$fixture/code-requirement.macho" unsigned "$fixture/authorization.macho"
"$fixture/code-requirement.macho" missing "$work/does-not-exist"
```

Use `TestCode` and `TestDR` together as the guest inputs. The `=` in `csreq -r`
introduces literal requirement source rather than a path to a requirement file.
For a comparison control, append one byte to a copy of `TestDR`: the
same signed invocation with that file must exit 8 without a success marker.

## Signing information (flags zero)

`signing-info.macho signed PATH IDENTIFIER` checks `SecCodeCopySigningInformation`
with `kSecCSDefaultFlags` (zero). After releasing the static code, the client
checks the dictionary type and ownership, then looks up its entries through
`CFDictionaryGetValue` and `NSDictionary`'s `objectForKey:`. It checks
that `kSecCodeInfoMainExecutable` is a file URL whose path matches `PATH` and
that `kSecCodeInfoIdentifier` matches `IDENTIFIER` byte for byte. In `unsigned
PATH` mode the call must still succeed and return the file URL, but the
identifier lookup must return `nil`. Neither mode validates a signature or
executes the input. Use absolute paths to regular files, not bundle directories.

The guest gate uses `TestCode` with `org.space.RequirementProbe` (exit 0),
then the same file with `org.space.RequirementProbX` (exit 5, no success line),
then unsigned `authorization.macho` (exit 0). Exit 2 means the information call
failed or returned no dictionary; exit 3 means the URL was absent or wrong.

### Run against two release binaries

From the repo root, set `SPECTACLE_APP` to `Spectacle.app` from the unpacked
[Spectacle 1.2 release](https://github.com/eczarny/spectacle/releases/tag/1.2).
Export `MBEDTLS_DIR` pointing to the pinned Mbed TLS checkout. Use Bash:

```bash
set -euo pipefail
work="$PWD/.amp/in/orb-backup/signing-info-client"
app="$work/Inspector.app/Contents"
mkdir -p "$app/MacOS" "$app/Resources"
printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Probe</string></dict></plist>' > "$app/Info.plist"
cp fixtures/darwin-security/signing-info.macho "$app/MacOS/Probe"
cp "$SPECTACLE_APP/Contents/MacOS/Spectacle" "$app/Resources/App"
cp "$SPECTACLE_APP/Contents/Frameworks/Sparkle.framework/Versions/A/Sparkle" "$app/Resources/Fw"
cp fixtures/darwin-security/authorization.macho "$app/Resources/Unsigned"
source scripts/darwin-providers.sh
build_darwin_providers "$work"
kernel=$(IN="$PWD/../inauguration/in-cli/target/release/in" bash scripts/select-kernel.sh "$work")
python3 scripts/pack-sci-image.py "$kernel" "$work/real.bin" "20:$work/Inspector.app" \
  "21:$work/libsystem.bin" "23:$work/foundation.bin" "24:$work/libobjc.bin" \
  "29:$work/corefoundation.bin" "39:$work/security.bin" \
  --bundle-resource App --bundle-resource Fw --bundle-resource Unsigned
qemu-system-x86_64 -cpu Nehalem -kernel "$work/real.bin" -m 512M -no-reboot -display none -monitor none -serial stdio
```

At `space>` enter these commands. Expect exits **0, 0, 5, 0**, respectively;
the third invocation deliberately changes just the last byte of the identifier.

```text
darwinrun cs signed /Applications/Inspector.app/Contents/Resources/App com.divisiblebyzero.Spectacle
darwinrun cs signed /Applications/Inspector.app/Contents/Resources/Fw org.sparkle-project.Sparkle
darwinrun cs signed /Applications/Inspector.app/Contents/Resources/App com.divisiblebyzero.SpectaclX
darwinrun cs unsigned /Applications/Inspector.app/Contents/Resources/Unsigned
halt
```

## Rebuild

Use Clang/LLD 19.1.7 and the [macOS 10.12 sparse SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repo root:

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-security/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/security-digest"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/security-digest/digest.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/security-digest/authorization.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/security-digest/code-requirement.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/security-digest/signing-info.macho"
```

The rebuild compares all four x86_64 PIEs byte-for-byte against the fixtures:

| Binary | Bytes | SHA-256 |
| --- | ---: | --- |
| `digest.macho` | 13,632 | `6d3ae3d27d896bd0b2ab06d9b6a50f66309e279cc84b8bcde2856b8777a55439` |
| `authorization.macho` | 12,880 | `a1cb6999995c577e6abc40b2f1031ff6945930cac90ab57fa18b2eedf9a035de` |
| `code-requirement.macho` | 14,144 | `94392f7fd2f8c63ad00da4327abb373103a0ac9eb6adfac91204f69b9b5b6ba9` |
| `signing-info.macho` | 14,184 | `f9557db2b323135c06b260f1e19c1b4796c60941c3eb483ef9b4e3251098d7c8` |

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
