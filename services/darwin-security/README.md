# Security.framework: transforms, authorization and static code checks

Build with `MBEDTLS_DIR=/src/mbedtls bash scripts/build-darwin-security.sh out/security.bin`.
The script archives the SHA-1, SHA-256, ASN.1, Base64 and Montgomery multiplication routines and headers from Mbed TLS 2.28.10,
commit `2fc8413bfcb51354c8e679141b17b3f1a5942561`, not the working tree.
It embeds the upstream license and requires Clang, Linux x86-64 headers,
NASM and GNU binutils. On x86-64 Linux, check the built Security and
CoreFoundation images with `python3 services/darwin-security/check-image.py out/security.bin out/corefoundation.bin`.

An optional second output, `out/commoncrypto.bin`, builds the independent
CommonCrypto provider from the same pinned SHA-1 source. The two binaries
share no writable state and neither needs the other mapped. CommonCrypto
exports the incremental C API through libSystem; its [SDK client](../../fixtures/darwin-commoncrypto/README.md)
checks caller-owned contexts without linking Security.framework.

Security reserves 64 KiB RX at `0x500ae000`. Load CoreFoundation's RX image
at `0x500d0000` (up to 64 KiB), the process-local shared slot pool at
`0x50008000` (RW/NX), and Foundation's string class. Only the first CF page
supplies export names and targets. No additional writable mapping is required.
Security reserves slots through the same scan lock as CF and AX. A constructor
publishes its tag and positive count after initializing the payload. CF owns
final destruction of Security containers, including their retained children;
Authorization's unique non-CF handles are freed by Security itself.
`SCW1` permits this image to run on the XML Foundation dispatch worker with
worker-capable CoreFoundation and libobjc. Connecting nodes, publishing input,
claiming a transform for execution and freeing authorization handles use the
existing slot lock. Hashing, verification, guest callbacks, error construction
and stream I/O run outside it. Security copies input bytes before decoding or
hashing them; with `CFW1` it snapshots the shared CFData storage under the same
lock as mutable append. Callers still own their references throughout a call
and must coordinate writes made through a borrowed mutable byte pointer.
The [SDK worker](../../fixtures/darwin-security/README.md#shared-digest-and-independent-authorization-on-a-dispatch-worker)
checks single execution, rights denial on both contexts and slot reuse.
Each exported constant is a pointer variable referring to an immutable
Foundation string (`DARWIN_STRING_CLASS`, byte pointer), as defined in
`services/darwin-objc-root-layout.inc` and `services/darwin-foundation.asm`.
The transform constants contain Apple's `SHA1 Digest`, `INPUT` and `OUTPUT` strings; this subset
accepts only those constant object identities, not arbitrary equal strings.

Create accepts `kSecDigestSHA1` and length 0 or 20. The transform occupies
one CF slot with type ID `0x53445431`, initially owned by its caller.
SetAttribute accepts `kSecTransformInputAttributeName` and a live CFData of
0–32 bytes. It copies the bytes and owns no reference to the source. Input
can be replaced before execution. Execute with missing input fails without
starting. Once started, Execute cannot be repeated, even if the result pool
is full. On success it returns an independently owned 20-byte CFData. Use
CFRelease on the transform and the result. These standalone digest operations
require a NULL error parameter.

`SecTransformConnectTransforms` accepts a file reader → SHA-1 digest edge and
an optional edge from that digest to an unset DSA verifier. NULL attribute names
select the default input and output. The group retains its transforms; the reader retains
the CFReadStream. Final release drops those references even if execution never
started. No kernel object or new descriptor authority is involved.

Executing the group opens an unopened stream or reads an open stream from its
current position. Without a verifier it hashes chunks until EOF and returns owned CFData. It does
not close a stream that is still retained by the caller. A refused edge disables
the group so an incomplete chain cannot return a digest in place of verification.
Read failures return NULL with an optional transform-domain CFError. Other graph
shapes and asynchronous transforms are not implemented.

`SecVerifyTransformCreate` retains an imported DSA public key and DER signature.
Its default mode treats input as plaintext: when connected to a digest, the
verifier hashes those 20 bytes with SHA-1 before checking the signature. It can
also take a CFData input directly. An executed verifier returns the CFBoolean
singleton for a match or mismatch. Malformed DER and unsupported parameters
return NULL, with an optional error. Supported modulus widths are 1,024, 2,048
and 4,096 bits, with a 160-bit subgroup order. The provider checks probable
primality, subgroup membership and scalar ranges on caller-supplied public
material. All temporary arithmetic uses the guest stack. There is no signing,
keychain, trust decision or installer authority in this interface.

`AuthorizationCreate` can allocate a process-local reference for an empty
request. `AuthorizationCopyRights` accepts an explicit empty set and can
return a separately owned empty item set. Release each with `AuthorizationFree`
or `AuthorizationFreeItemSet`, respectively. They share the process's 64 slots
with digest transforms and CFData but are not CF objects. After free, a slot
can be reused. Neither the reference nor its contents are a Space capability.

The provider denies every nonempty request or environment, including requests
to extend or preauthorize rights. `AuthorizationExecuteWithPrivileges` never
executes a tool or opens a pipe. There is no authentication dialog, external
authorization form, identity lookup or privileged broker. All five functions
execute as ordinary guest code; no kernel call or grant was added.

`SecStaticCodeCreateWithPath` reads a thin x86_64 executable or dylib at an
absolute URL in the guest's read-only package namespace. It retains the URL so
subsequent queries can reopen the same file. Replaceable `/tmp` names and bundle
directories are not supported. No call maps the file as code, evaluates trust or
grants execution. Each read closes its descriptor before returning.

`SecCodeCopyDesignatedRequirement` returns an owned reference or
`errSecCSUnsigned`; `SecRequirementCopyData` returns independently retained CFData.
The parser checks the index tables and serialized expression; the provider accepts
explicit requirements up to 1,024 bytes and does not synthesize implicit ones.
The requirement owns its data. Releasing a parent does not invalidate a copied child.

`SecRequirementCopyString` renders the stored expression into an independently
owned CFString. It supports identifiers, `anchor apple generic`, AND/OR, and
certificate fields (named or OID) with existence or equality tests. Operands are
printable ASCII; output is at most 1,023 bytes and expressions at most 16 levels
deep. Unsupported predicates, malformed expressions and insufficient space
return an error without publishing partial text. The text describes a condition;
the provider does not check whether the code satisfies it.

`SecCodeCopySigningInformation` with default flags returns a Foundation dictionary
with the executable NSURL and, for signed files, the primary CodeDirectory's
identifier (1–255 ASCII bytes). `kSecCodeInfoUnique` contains the first 20 digest
bytes of the selected CodeDirectory, not the executable. The provider reads the
primary and contiguous alternate directories, checks their identifiers and hashes
the strongest supported choice in chunks: full SHA-256, truncated SHA-256, then
SHA-1. No directory may exceed 1 MiB. Unsupported combinations omit the hash
rather than falling back to a weaker candidate. An unsigned file returns neither
identifier nor hash. Both Foundation and CF use the same dictionary and reference
count. Extended flags are unsupported. Reading the hash does not verify the code
pages, resource seals, signature or certificate chain.

`SecStaticCodeCheckValidityWithErrors` checks the selected CodeDirectory's
ordinary code slots for immutable thin files, with default flags or
`kSecCSCheckAllArchitectures`. The signed range must cover the complete prefix
before the signature and fit 16 MiB. The final page uses its actual byte count.
A mismatch returns `errSecCSSignatureFailed`; no signature returns `errSecCSUnsigned`.
Even matching pages return `errSecCSUnimplemented`: no CMS, special-slot,
resource-seal, caller requirement or trust evaluation is implemented. A caller
requesting error details receives the OSStatus in a Foundation NSError through
the CFError interface. There is no success or additional execution authority.

`SecItemImport` accepts one DSA public key with explicit parameters, encoded as
DER SubjectPublicKeyInfo or `PUBLIC KEY` PEM. It infers or checks OpenSSL format
and public-key type. Input CFData is bounded by the guest heap (3,840 bytes),
and the decoded DER must fit 2,048 bytes. No filename hint, parameters, flags
or keychain destination is supported. Private keys and trailing material are refused.
The returned CFArray owns the SecKey, which owns immutable DER. `SecItemExport`
returns that DER with a separate retain. `SecKeyGetBlockSize` reports the byte
width of the unsigned modulus. Import checks encoding and integer ranges, not
primality, subgroup membership, signature validity or trust.

Upstream: [digest selection](https://github.com/apple-oss-distributions/Security/blob/db15acbe6a7f257a859ad9a3bb86097bfe0679d9/OSX/libsecurity_transform/lib/Digest.cpp#L290-L319),
[digest constants](https://github.com/apple-oss-distributions/Security/blob/db15acbe6a7f257a859ad9a3bb86097bfe0679d9/OSX/libsecurity_transform/lib/SecDigestTransform.cpp#L7-L17),
[input key](https://github.com/apple-oss-distributions/Security/blob/db15acbe6a7f257a859ad9a3bb86097bfe0679d9/OSX/libsecurity_transform/lib/SecTransform.cpp#L16).
