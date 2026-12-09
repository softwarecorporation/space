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

## Shared digest and independent authorization on a dispatch worker

Use `security-worker.macho` with worker-capable Security, XML Foundation and
its parser, CoreFoundation, counted libobjc, and libSystem. With the fixture
packaged as `sec`, the guest command is `darwinrun sec --space`. Expected stdout:

```text
Security worker: XML digest ready
Security worker: one SHA-1 result; both admin requests denied, no pipes
Security worker: reused all 64 slots: PASS
```

Main queries `/input/abc` in an in-memory XML document. It copies the node
name into CFData, sets that input on a standalone SHA-1 transform, then
releases the input. Main and a default-priority global dispatch worker each
own a reference to the same transform. They check their `NSThread` identities
and rendezvous before either calls `SecTransformExecute` and before either
releases its reference. Exactly one call must return CFData with the known
20-byte SHA-1 of `abc`; the other must return NULL. The winner is unspecified.

Each context creates its own authorization reference and receives an allocated
empty rights set. Both hold those objects at a rendezvous. Each checks that
its admin request clears the rights output and returns `errAuthorizationDenied`,
then checks the same status and a cleared pipe for the provider's execution
denial. The probe supplies an empty tool path and no arguments or interaction
flag. It requires `--space` and refuses a Foundation with `NSURLSession` before
calling Authorization Services. Neither launch nor native privilege execution
is part of this test.

After both callers release their results, transforms, rights and references,
main holds 64 CFData objects at once and reads each object's distinct byte
before releasing any of them. This detects even one leaked shared slot without
probing a freed address. A passing guest exits 0. Exit 1 indicates a thread
identity mismatch; 2–4 cover XML, digest setup and result; 5–8 cover rights
and denial; 9 indicates slot reuse failure; 10 indicates stdout failure;
64 indicates a refused invocation. Use a timeout: an unserviced global queue
cannot pass the rendezvous.

## Stream-to-SHA-1 group

`stream-group.macho` takes an absolute resource path and a 40-character
lowercase SHA-1, `missing`, or `cycle`. It passes the unopened `NSInputStream` to a
Security read transform, connects its output to a 20-byte SHA-1 digest in a
group, and releases both transforms before executing the group. Success
requires CFData of exactly 20 bytes and compares every byte. This tests
the digest step, not Sparkle signature verification.

The gate generates 131,101 deterministic bytes (SHAKE256 of the ASCII string
`Space stream group`) and selects that file and an empty file for the guest.
The host computes expected digests with `sha1sum`; they are
`5af7bfed5212cc34d219dcf53cba706c688114b1` and
`da39a3ee5e6b4b0d3255bfef95601890afd80709`, respectively. An unselected
copy of the archive must fail to open, and changing only the last expected
hex digit must produce exit 5 with no success line.

Two refusal controls apply to the bounded Space profile:

- `missing`: the group must connect, but execution must return NULL and a
  CFError in `com.apple.security.transforms.error` with code 10
  (`kSecTransformErrorInvalidInput`). Apple's `SecTransformReadTransform.cpp`
  constructs this error on open failure; the macOS 27.2 missing-file run
  timed out after 30 seconds, so this is not an observed native result.
- `cycle`: after connecting the reader to the digest, the client attempts
  to connect the digest output to its own input. The second connection must
  return NULL and a CFError. Executing that group must also return NULL and
  a CFError, not the digest of the accepted first edge.

## Stream-to-SHA-1-to-DSA group

[`verify-group.macho`](verify-group.md) adds Sparkle's default DSA verify
transform. The client checks Boolean identity and `boolValue` against a
generated archive, a changed archive, a different signature and a wrong key.
The linked instructions cover the same client's use with release inputs.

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

## Designated requirement bytes and text

`code-requirement.macho` reads signing metadata for a Mach-O at an absolute
`PATH`. It never runs or modifies that executable and makes no trust decision.
Each successful invocation prints one line and exits 0:

| Arguments | Expected result | Success line |
| --- | --- | --- |
| `signed PATH EXPECTED` | `SecRequirementCopyData` returns exactly the bytes of the independent binary requirement at `EXPECTED`. The client reads the file through `open`/`read` and requires EOF after the last matching byte. | `Security code requirement signed: PASS` |
| `text ABS_CODE ABS_TEXT_FILE` | `SecRequirementCopyString` with default flags returns a CFString. After releasing the requirement, the client compares the string's UTF-8 byte length and every byte with `ABS_TEXT_FILE`. Both paths must be absolute; the file contains the requirement expression with no trailing newline. | `Security requirement text: PASS` |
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
In `text` mode the result's type ID must match the nonzero `CFGetTypeID` of an
independent string created with `CFStringCreateWithCString`.

Exit 64 means incorrect arguments. Exits 1–3 indicate a URL/static-code creation
or output error, 4 a static-code type or retain error, 5 a wrong unsigned result,
6 a requirement copy/type/retain error, 7 a data copy/type error, 8 a binary
read or comparison failure, and 9 a failed `puts`. In `text` mode, exit 10 means
the string copy or type check failed; exit 11 means the UTF-8 comparison failed
or the expected file could not be read.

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
printf '%s' 'identifier "org.space.RequirementProbe"' > "$work/TestText"
"$fixture/code-requirement.macho" text "$work/TestCode" "$work/TestText"
"$fixture/code-requirement.macho" unsigned "$fixture/authorization.macho"
"$fixture/code-requirement.macho" missing "$work/does-not-exist"
```

Use `TestCode` and `TestDR` together as the guest inputs. The `=` in `csreq -r`
introduces literal requirement source rather than a path to a requirement file.
For a comparison control, append one byte to a copy of `TestDR`: the
same signed invocation with that file must exit 8 without a success marker.
Appending a newline to a copy of `TestText` must likewise make `text` exit 11
without a success marker.

## Signing information (flags zero)

`signing-info.macho signed PATH IDENTIFIER` checks `SecCodeCopySigningInformation`
with `kSecCSDefaultFlags` (zero). After releasing the static code, the client
checks the dictionary type and ownership, then looks up its entries through
`CFDictionaryGetValue` and `NSDictionary`'s `objectForKey:`. It checks
that `kSecCodeInfoMainExecutable` is a file URL whose path matches `PATH` and
that `kSecCodeInfoIdentifier` matches `IDENTIFIER` byte for byte. In `unsigned
PATH` mode the call must still succeed and return the file URL, but the
dictionary must contain neither `kSecCodeInfoIdentifier` nor `kSecCodeInfoUnique`.
Use absolute paths to regular files, not bundle directories. No mode validates
a signature or executes the input.

`cdhash PATH HEX` uses the same flags-zero call. `HEX` must contain exactly 40
lowercase hexadecimal digits. The client retains `kSecCodeInfoUnique`, releases
the dictionary, then checks the retained value's CFData type, length, and all
20 bytes. For the checked-in `TestCode`, the expected CDHash is
`3ab7106efdf2d6f62b1ad971e035ae5f34d0dae1` (the first 20 bytes of SHA-256
over its CodeDirectory, not the hash of the entire executable).

| Arguments (use absolute paths) | Expected output line | Exit |
| --- | --- | ---: |
| `signed TestCode org.space.RequirementProbe` | `Security signing info signed: PASS` | 0 |
| `signed TestCode org.space.RequirementProbX` | none | 5 |
| `unsigned authorization.macho` | `Security signing info unsigned: PASS` | 0 |
| `cdhash TestCode 3ab7106efdf2d6f62b1ad971e035ae5f34d0dae1` | `Security signing info cdhash: PASS` | 0 |
| `cdhash TestCode 3ab7106efdf2d6f62b1ad971e035ae5f34d0dae0` | none | 9 |

Exit 64 means invalid arguments, including malformed hex. Exit 1 means static-code
creation failed. Exit 2 means the signing-information call or dictionary check
failed. Exit 3 means the file URL is absent or wrong. In `unsigned` mode, exit 4
means the identifier is present; exit 10 means the CDHash is present. In `cdhash`
mode, exit 7 means the value is absent or not CFData, exit 8 means the length is
not 20, and exit 9 means the bytes are unavailable or differ. Exit 6 means
`puts` failed.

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

## Static validity errors

`static-validity.macho MODE PATH` tests Space's thin-file profile, not macOS
trust policy. `PATH` is an absolute path to a selected immutable resource.
The guest gate exercises these inputs without executing them:

| Mode | File | Expected `OSStatus` |
| --- | --- | ---: |
| `changed` | `TestCode` with the last byte of the final partial code page flipped (offset 12879), signature untouched | `-67061` |
| `unsigned` | `authorization.macho` | `-67062` |
| `unverified` | Unmodified `TestCode`: code pages match, remaining signature unverified | `-67072` |

Each mode calls `SecStaticCodeCheckValidityWithErrors` with flags zero and one
(`kSecCSCheckAllArchitectures`), with and without a CFError output. The client
checks the retained error's code and `NSOSStatusErrorDomain` after it releases
the static code and drains the autorelease pool. No mode expects success from
Security. An exit of 0 means the client observed the expected failure, not
that the file is trusted. Running `changed` on unmodified `TestCode` must exit 2.

## DSA public-key import and export

`key-import.macho valid INPUT BLOCK_BYTES EXPECTED_DER` reads an absolute file
path into CFData and calls `SecItemImport` with Sparkle's arguments: OpenSSL
format, public-key type, zero flags, and no filename hint, parameters or keychain.
It checks both returned hints and requires a CFArray containing exactly one
item. After releasing the input and array, it checks the retained item's
`SecKeyGetTypeID` and `SecKeyGetBlockSize`. It then exports the key with
`SecItemExport(key, kSecFormatOpenSSL, 0, NULL, &data)`, releases the key,
and compares the exported CFData's length and bytes with `EXPECTED_DER`.
`malformed INPUT` requires import failure with no returned key. File reads are
limited to 2,048 bytes, large enough for both encodings used here. This tests
public-key representation and ownership, not signature verification or trust.

The input is a fresh OpenSSL DSA key (1,024-bit `p`, 160-bit `q`); neither the
Spectacle release key nor any application resource is included. The generation
command below documents provenance; it produces a different key each run and
discards the private key. Rebuilds use the fixed public PEM and reproduce the
independent DER reference with the second command.

```bash
# OpenSSL 3.5.7, in a scratch directory
openssl dsaparam 1024 160 | openssl genpkey -paramfile /dev/stdin -out /dev/null -outpubkey dsa-public.pem
openssl pkey -pubin -in dsa-public.pem -outform DER -out dsa-public.der
```

| Input | Bytes | SHA-256 |
| --- | ---: | --- |
| `dsa-public.pem` | 654 | `ed6cf182b910016c242166668da831ba4de8f220a9631f327e33329b47ade49d` |
| `dsa-public.der` | 444 | `003b92e46a70686aa087f7bd01a8c476e3c026b0d0b26224c262b076cda0a204` |

On macOS, use absolute paths to the selected files:

```bash
f="$PWD/fixtures/darwin-security"
"$f/key-import.macho" valid "$f/dsa-public.pem" 128 "$f/dsa-public.der"
"$f/key-import.macho" valid "$f/dsa-public.der" 128 "$f/dsa-public.der"
```

The guest gate packages `Pem`, `Der`, and `Bad` under the bundle's Resources.
`Bad` differs from `Der` only in its outer tag (`0x31` instead of `0x30`).
The expected transcript covers five launches:

| Mode and selected files | Success line | Exit |
| --- | --- | ---: |
| `valid Pem 128 Der` | `Security key import valid: PASS` | 0 |
| `valid Der 128 Der` | `Security key import valid: PASS` | 0 |
| `valid Pem 127 Der` | none (wrong block length) | 6 |
| `valid Pem 128 Bad` | none (same length, wrong export bytes) | 9 |
| `malformed Bad` | `Security key import malformed: PASS` | 0 |

Other exits are 64 for invalid arguments, 1 for a file or CFData creation
failure, 2 for accepting malformed data or returning items on failure, 3 for
import or format/type failure, 4 for array type/count, 5 for key type or
ownership, 7 for output failure, and 8 for export status or CFData type.

## Rebuild

Use Clang/LLD 19.1.7 and the [macOS 10.12 sparse SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repo root:

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-security/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/security-digest"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/security-digest/digest.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/security-digest/authorization.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/security-digest/security-worker.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/security-digest/code-requirement.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/security-digest/signing-info.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/security-digest/static-validity.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/security-digest/key-import.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/security-digest/stream-group.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/security-digest/verify-group.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/security-digest/verify-group-worker.macho"
```

The rebuild compares all ten x86_64 PIEs byte-for-byte against the fixtures:

| Binary | Bytes | SHA-256 |
| --- | ---: | --- |
| `digest.macho` | 13,632 | `6d3ae3d27d896bd0b2ab06d9b6a50f66309e279cc84b8bcde2856b8777a55439` |
| `authorization.macho` | 12,880 | `a1cb6999995c577e6abc40b2f1031ff6945930cac90ab57fa18b2eedf9a035de` |
| `security-worker.macho` | 19,816 | `df770229fde809da0b330d893e7cd4df426807065a7615641e25d5192ea87a33` |
| `code-requirement.macho` | 18,504 | `775f408ae9a549017b63fa25882e6f03d03bd9a259cccd0f38b6c64c45296f74` |
| `signing-info.macho` | 18,552 | `b2db60c5fea7f13672c66e2292f49d482de5be843efc34df11dfedd5abede639` |
| `static-validity.macho` | 13,800 | `3ea097127b0ed82ff50c4185a44f3a7dbe6b9625a9338031cfe698b7f7fe127a` |
| `key-import.macho` | 13,680 | `fd8667e8d5ac4e4b2458eb1a8b946bb6b0f3fdc58495e534eaa68c1dd07685ad` |
| `stream-group.macho` | 14,592 | `d549052f2c5d6692668aa415ca116a0ecd56903345422b14b369fdae5400ca03` |
| `verify-group.macho` | 18,984 | `f01fe721a293e8b1ec601ad551b6de4790841fb86b317f3107e88985e824ac83` |
| `verify-group-worker.macho` | 19,824 | `b963d4487800af253f1ae756eb15b7560ee9663c52e9085e6e3d27fb0ed0e3cf` |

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
