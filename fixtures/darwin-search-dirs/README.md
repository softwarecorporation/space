# Foundation search directories

`search-dirs.macho` asks `NSSearchPathForDirectoriesInDomains` for user
caches and local applications with `expandTilde:YES`. It calls `count`,
`objectAtIndex:` and `UTF8String` through the SDK's Objective-C interfaces.
It retains and releases both results before reading them. The two static
arrays live in read-only provider memory, so neither needs a writable reference
count. Dynamically allocated arrays still track ownership.

`scripts/check-foreign-syscalls.sh` packages the same executable three ways:

| Image | Guest argument | Expected local applications |
| --- | --- | --- |
| Standalone Mach-O | `empty` | Non-nil, zero entries |
| `Search.app` without selected resources | `empty` | Non-nil, zero entries |
| `Search.app` with `--bundle-resource Marker` | `selected` | One entry, `/Applications` |

User caches and user-domain applications must be non-nil and empty in all
three cases. An all-domains application search with `expandTilde:NO` must
have the same count as the local applications search. In the selected
case the client compares the returned UTF-8 bytes, prints them and uses them as
the prefix for opening `Search.app/Contents/Resources/Marker`. It reads the
packaged byte `S` and checks that opening it for writing fails. In the other
two cases opening that file must fail. This
tests Space's selected resource namespace, not the host's Applications folder.

The same client calls `-[NSFileManager URLForDirectory:inDomain:appropriateForURL:create:error:]`
with `create:NO` and `YES`. A selected marker makes the local applications
directory searchable; the returned file URL spells `file:///Applications/`.
The client retains it across pool drain, then retains its `path`, releases the
URL and opens the marker using that path. Without selected resources the local
lookup must return nil with `NSFileNoSuchFileError`. In all three images a
user Application Support lookup must return nil and an NSError with the Cocoa
domain, missing-file code and a nonempty description. User Library also fails
when passed a null error pointer. Combining user and local domains is refused.

The client also retains the `URLsForDirectory:inDomains:` result for local
applications across an autorelease pool drain. Without selected resources it
must be a non-nil empty array. With the marker it must contain one URL. The
client retains `urls[0]` (`objectAtIndexedSubscript:`), releases the array,
then checks that the file URL spells `file:///Applications/` and its path
matches the single-directory lookup before releasing the URL.

In all three images the client checks that `NSTemporaryDirectory()` returns
`/tmp/` and uses those bytes to form the name `probe`. It creates the file
exclusively, rejects a duplicate create, writes `AB`, and reads from two
independent opens. Seeking one descriptor must not change the other's offset.
Traversal and nested creates must fail. The client unlinks `probe` while
one descriptor remains open and recreates its name with owner-read permission.
The original descriptor still reads `B`; the replacement contains `Z` and
cannot be reopened for truncation. The client leaves the replacement linked.

`NSHomeDirectory()` supplies `/Users/guest`. The client checks that the
directory exists and is writable but cannot be removed. It creates another
`probe` there and reads `H` from it while the temporary file still reads `Z`.
Traversal, other users and names that merely start with `guest` must fail.
Neither file persists beyond the current activation.

With the additional argument `bounds`, the client runs those same checks, prints
`index at count`, then calls `[apps objectAtIndex:[apps count]]`. Space must stop
the guest with status 127; the client itself returns 6 if the send returns.
Each image runs normal, bounds, normal in one boot. Exclusive creation of
`probe` must succeed after both successful and terminated activations.

## Rebuild and verify

From the repository root, using LLVM 19 and the [macOS 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
bash fixtures/darwin-search-dirs/rebuild.sh \
  .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk \
  .amp/in/orb-backup/search-dirs-fixture/rebuilt
```

The script checks both Foundation functions, libobjc dispatch, and libSystem
`open`, `read`, `write`, `lseek`, `close` and `unlink` bindings, then compares
the result byte-for-byte with the fixture. The guest assertions run separately
with `bash scripts/check-foreign-syscalls.sh`.
