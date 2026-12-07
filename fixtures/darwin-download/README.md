# NSURLDownload resume policy and start refusal

`./fixtures/darwin-download/client.macho check` calls Foundation's
`+[NSURLDownload canResumeDownloadDecodedWithEncodingMIMEType:]`. Success
prints `NSURLDownload: PASS` and exits 0. A mismatch exits with its row number:

| Exit on mismatch | MIME type | Expected |
| ---: | --- | --- |
| 1 | `application/macbinary` | YES |
| 2 | `text/plain` | NO |
| 3 | `application/gzip` | NO |
| 4 | `application/zip` | NO |
| 5 | `application/x-space-unknown` | NO |
| 6 | `Application/Mac-BinHex40` | YES |
| 7 | `APPLICATION/MACBINARY` | YES |
| 8 | `application/macbinary; version=1` | NO |
| 9 | `application/x-macbinary` | NO |
| 10 | `application/x-mac-binhex40` | NO |

`./fixtures/darwin-download/client.macho start` prepares a file URL for
`/etc/hosts`, an `NSURLRequest`, a `DownloadProbe` delegate and an allocated
`NSURLDownload`. It writes `NSURLDownload: sending initWithRequest:delegate:`
immediately before sending the initializer. Space must stop the guest at that
call (exit 127), without `NSURLDownload: delegate began` or
`NSURLDownload: initWithRequest:delegate: returned`. A returned object exits
90; a returned `nil` exits 91. Neither counts as a refusal. This mode uses
no network URL and never runs a download event loop.

## Rebuild and compare

From the repository root, with Clang and LLD 19:

```sh
bash fixtures/darwin-download/rebuild.sh \
  .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk \
  .amp/in/orb-backup/download-client-rebuilt
```

The script links the x86_64 Mach-O against the 10.12 SDK and compares it
byte for byte with `client.macho`.
