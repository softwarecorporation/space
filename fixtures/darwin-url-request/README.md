# NSURLRequest and NSMutableURLRequest

This x86_64 SDK client constructs requests in memory. It never resolves the
host, opens a connection, or sends a request.

## macOS and Space results

`check` constructs an immutable request for `https://example.test/feed` with
`NSURLRequestReloadIgnoringLocalCacheData` and a 2.75-second timeout. It checks
the URL's absolute string, cache policy, timeout and `GET` method. Two mutable
requests share the archive URL, not headers: the first must start with the
protocol cache policy, a 60-second timeout, `GET` and no `User-Agent`. Setting,
replacing and removing that header with different spellings must leave the
other request's value intact. On macOS 27.2 and in Space under QEMU, the
included Mach-O printed one line and exited **0**:

```text
NSURLRequest: PASS
```

`unsupported` writes the first line directly to stdout before sending
`HTTPBodyStream` to a request with no body. macOS returned `nil`, printed
both lines and exited **90**:

```text
NSURLRequest: sending HTTPBodyStream
NSURLRequest: HTTPBodyStream returned nil
```

Space printed only the first line and stopped the guest with exit **127**
because it does not implement `HTTPBodyStream`.

## Rebuild and compare

Use Clang/LLD 19.1.7 and the [macOS 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository
root, with the SDK available locally:

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/url-request/fixture/rebuild
bash fixtures/darwin-url-request/rebuild.sh "$sdk" "$out"
sha256sum "$out/url-request.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/url-request.macho"
```

The script uses `cmp` to check the rebuilt Mach-O against the included file:
17,856 bytes, SHA-256 `87e454a1ef72d19020603d03319b196b7e799069b91f3b412895015411ac1f80`.
