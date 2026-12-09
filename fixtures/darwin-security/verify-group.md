# Sparkle's DSA verification group

`verify-group.macho true|false ARCHIVE PUBLIC_KEY SIGNATURE_DER` takes three
absolute paths. It streams the archive, imports the public key with
`SecItemImport` and passes the DER signature to `SecVerifyTransformCreate`.
It connects reader → 20-byte SHA-1 digest → verify in one group and executes
the **group**. Like [Sparkle's verifier](https://github.com/sparkle-project/Sparkle/blob/945968a0ef19fb9ea87a0864468a67890ee233d7/Sparkle/SUDSAVerifier.m#L105-L167),
it does not set `kSecInputIsDigest`. The verifier's default plaintext mode
hashes the 20 bytes **again**. Sparkle's [signing script](https://github.com/sparkle-project/Sparkle/blob/945968a0ef19fb9ea87a0864468a67890ee233d7/bin/sign_update#L9)
uses the same two stages.

The expected result is `kCFBooleanTrue` or `kCFBooleanFalse`, not NULL or
a CFError; the client also checks `CFBooleanGetTypeID()` and Sparkle's
`NSNumber.boolValue`. This matches [Apple's verifier implementation](https://github.com/apple-oss-distributions/Security/blob/db15acbe6a7f257a859ad9a3bb86097bfe0679d9/OSX/libsecurity_transform/lib/SecSignVerifyTransform.c#L563-L597).
An exit of 0 means the actual Boolean matched the expectation. Exit 1 means
input/import/creation failed; 2 means connection failed; 3 means execution
returned an error, NULL or a non-Boolean; 4 means wrong Boolean; 5 means
output failed; 64 means invalid arguments. Failures before output print
neither result marker. This checks a legacy detached signature, not trust or
the safety of installing an update.

## Global dispatch worker variant

`verify-group-worker.macho` accepts the same arguments. Main submits a Block
to the default-priority global queue and waits for its exit status. The Block
requires a non-main `NSThread` distinct from the thread that submitted it;
an identity mismatch exits 6 without a result marker. Run with a timeout so
an unserviced queue fails the test.

On every launch the worker runs the original check, including opening the
files, importing the key, creating and executing the group, checking the
returned Boolean, releasing resources and draining its own autorelease pool.
Main never verifies a signature on its behalf. With the executable named
`verify`, example Space commands and their expected stdout are:

```text
space> darwinrun verify true /Archive /Key /Sig
Security DSA verify: true
space> darwinrun verify false /ChangedZip /Key /Sig
Security DSA verify: false
```

Both runs must exit 0. Substitute the actual selected absolute resource paths
when using a bundle. The SDK imports for streams, item import, group execution
and Boolean identity have the same library ordinals as in the main-only build.

## Run on macOS

From the repo root on a Mac capable of running x86_64 binaries:

```bash
f="$PWD/fixtures/darwin-security"
w="$PWD/.amp/in/orb-backup/verify-fixture"; mkdir -p "$w"
a="$f/verify-archive.zip"; k="$f/verify-public.pem"; s="$f/verify-signature.der"
# A valid same-length ZIP with only its one-byte archive comment changed.
python3 -c 'from pathlib import Path as P; import sys; b=P(sys.argv[1]).read_bytes(); assert b[-1:]==b"A"; P(sys.argv[2]).write_bytes(b[:-1]+b"B")' "$a" "$w/ChangedZip"
"$f/verify-group.macho" true  "$a"            "$k"                 "$s"
"$f/verify-group.macho" false "$w/ChangedZip" "$k"                 "$s"
"$f/verify-group.macho" false "$a"            "$k"                 "$f/verify-single.der"
"$f/verify-group.macho" false "$a"            "$f/dsa-public.pem" "$s"
"$f/verify-group.macho" true  "$w/ChangedZip" "$k"                 "$s"  # exit 4, no marker
```

The guest transcript gate in `scripts/check-foreign-syscalls.sh` runs these
five cases, then repeats the original valid case. In order, the expected
marker suffixes after `Security DSA verify: ` are `true`, `false`, `false`,
`false`, no marker, `true`; exits are **0, 0, 0, 0, 4, 0**. Run it as
described under [Guest transcript check](README.md#guest-transcript-check).

## Check optional release inputs

Pass the original archive **without extracting or repacking it**, the trusted
public key, and the base64-decoded appcast signature. The 2,048-byte input
limit applies only to each of the key and signature files, not the streamed
archive. For example, on macOS, with the original Spectacle 1.2 ZIP and
unpacked application (the appcast enclosure for version 672):

```bash
printf '%s' 'MCwCFAnBeYfWcacq2FRxyg+00dUrfdWvAhQlF/zizPXopTTTQKInu4EPY1AViQ==' |
  openssl base64 -d -A > "$w/ReleaseSig"
"$f/verify-group.macho" true "$SPECTACLE_ZIP" \
  "$SPECTACLE_APP/Contents/Resources/dsa_public.pem" "$w/ReleaseSig"
```

Independent OpenSSL check (works on Linux too): `openssl dgst -sha1 -binary
"$SPECTACLE_ZIP" | openssl dgst -sha1 -verify
"$SPECTACLE_APP/Contents/Resources/dsa_public.pem" -signature "$w/ReleaseSig"`.
The 2,833,274-byte release archive has SHA-256
`766d5bf3b404ec567110a25de1d221290bc829302283b28ed0fbe73b9557f30c`.
Do not substitute its SHA-1 file for the archive; that would add a hash step.

For a manual Space run, the [signing-info packing recipe](README.md#run-against-two-release-binaries)
uses the same five providers. Copy `verify-group.macho` to the bundle executable
and copy the archive, public key and DER signature into `Contents/Resources` as
`Archive`, `Key`, `Sig`. Replace the three resource selections with
`--bundle-resource Archive --bundle-resource Key --bundle-resource Sig`. For
`Inspector.app`, enter:

```text
darwinrun verify true /Applications/Inspector.app/Contents/Resources/Archive /Applications/Inspector.app/Contents/Resources/Key /Applications/Inspector.app/Contents/Resources/Sig
```

Select only files that fit the packager's bundle-record limit. The original
2 MiB limit is too small for that Spectacle ZIP; a native run or a guest with
a sufficiently large resource contract is needed to exercise the full archive.
No release binaries, signatures or keys are needed by the automated gate.

## Generated fixture provenance

The checked-in ZIP contains only `README.txt` (`Space DSA fixture.\n`
repeated 4,096 times, stored uncompressed). The final byte is the archive
comment `A`. The public key was generated for this test (DSA 1,024/160), not
copied from an updater. The two signatures were produced with the same
throwaway private key, which was never saved. `verify-single.der` is valid
under ordinary single-hash DSA and **must fail** under Sparkle verification.
The wrong key is the existing `dsa-public.pem` import fixture. Its `q` is
smaller than the signature's `r`. On macOS 27.2 this exact key/archive pair
with signature SHA-256 `c10a63271cb1d740c79f38a22acbe2b3c924ee7464a7924a928810e4851bb1a2`
returned `kCFBooleanFalse`, not an execution error.

To generate another key/signature pair for the existing ZIP in a scratch
directory with Bash and OpenSSL 3.5:

```bash
priv=$(openssl dsaparam 1024 160 | openssl genpkey -paramfile /dev/stdin -outpubkey public.pem)
openssl dgst -sha1 -binary "$a" | openssl dgst -sha1 -sign <(printf '%s\n' "$priv") -out double.der
openssl dgst -sha1 -sign <(printf '%s\n' "$priv") -out single.der "$a"
unset priv
```
