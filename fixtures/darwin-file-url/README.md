# NSURL file paths

`client.macho` is an x86_64 Objective-C executable linked against the macOS
10.12 SDK. Run `./client.macho check` on an Intel Mac or under Rosetta. The
same binary runs in Space with libSystem, libobjc, Foundation and
CoreFoundation selected.

`check` expects `/tmp` to exist and `/tmp/space-file-url-missing #%?.txt` to
be absent. It does not create or remove either path. The URL must preserve the
missing filename in `path` and in its NUL-terminated filesystem representation,
but spell the four reserved characters as `%20%23%25%3F` in `absoluteString`.
A buffer one byte short must be refused; its contents on failure are not
specified.

`fileURLWithPath:@"/tmp"` must recognize the existing directory without a slash
in the input: `path` is `/tmp`, but `absoluteString` is `file:///tmp/`.
For `/tmp/Space Folder`, `isDirectory:YES` adds a slash only to the URL text.
With `isDirectory:NO`, both `/tmp/Space Folder` and `/tmp/Space Folder/` must
produce the path `/tmp/Space Folder` and the URL `file:///tmp/Space%20Folder`.
The root path remains `/`. The HTTP control makes no network request.

The client retains the URL through CoreFoundation, checks its type against
`CFURLGetTypeID()`, and retains its `path` string separately. It checks the
string again after releasing its URL reference and constructing other URLs.
On macOS it also drains the URL's autorelease pool before its final `CFRelease`.
Space has no such pool: this checks survival of the client's release, not
deallocation of the launch-owned convenience object.

`check` must print `NSURL file path: PASS` and exit 0. `relative` is a
Space-only refusal check: it writes `NSURL file path: trying relative path`
before asking for `notes/file.txt`. Space must stop the guest with exit 127
rather than return any URL or `nil` (the client's fallback exit is 90).
[`check-foreign-syscalls.sh`](../../scripts/check-foreign-syscalls.sh) compares
the complete `check`, `relative`, `check` command transcript.

## Rebuild and compare

From the repository root with Clang/LLD 19 and the [local macOS 10.12
SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/file-url-client-rebuild
bash fixtures/darwin-file-url/rebuild.sh "$sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/client.macho"
```

The script compares the rebuilt executable byte for byte with `client.macho`.
