# Read the session login-items list

[Spectacle 1.2's login-item helper](https://github.com/eczarny/spectacle/blob/eacf5bb6499257c83e03f51660f38106af8ee914/Spectacle/Sources/SpectacleLoginItemHelper.m#L5-L31)
opens `kLSSharedFileListSessionLoginItems`, transfers its copied snapshot to ARC,
and enumerates it to look for the application bundle. It resolves an item URL
only if there is an item. The preferences controller reads this result when
displaying the checkbox; inserting or removing an item is a separate action.

Space exposes an empty **guest** session, not the host's login items. Neither
sealed package entries nor files in the activation's `/tmp` are registered
with a session startup service. `LSSharedFileListCreate` accepts only this
list identifier (including an equal CFString), the default allocator and no
options. An unsupported list returns `NULL`, not an empty array. The SDK
declares a `CFStringRef` variable; its export is a pointer slot, not text or
a function. The [string spelling](https://github.com/darlinghq/darling/blob/b42c50f51cb3a0e4534fc0391e63a0a5dce299e9/src/frameworks/CoreServices/src/LaunchServices/constants.c)
is `com.apple.LSSharedFileList.SessionLoginItems`.

Each list handle owns one slot in the existing 64-slot CF pool. A valid handle
refers to a single immutable revision. Copying the snapshot retains that
revision's CFArray, whose NSArray representation is an immutable singleton.
It has count zero, terminates fast enumeration, remains valid after the list's
last release and needs no additional slot even when the pool is full. An
optional `UInt32` receives the same seed as `LSSharedFileListGetSeedValue`.
Invalid list arguments return `NULL` without writing a seed (Space behavior).
There is no insert, remove, resolve, persistence or startup implementation.

## Rebuild and run

From the repository root, rebuild the x86_64 client against the [10.12 SDK's
LSSharedFileList.h](https://github.com/phracker/MacOSX-SDKs/blob/041600eda65c6a668f66cb7d56b7d1da3e8bcc93/MacOSX10.12.sdk/System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/SharedFileList.framework/Versions/A/Headers/LSSharedFileList.h):

```sh
b=.amp/in/orb-backup
bash fixtures/darwin-login-items/rebuild.sh "$b/apple-cli/apple-sdks/MacOSX10.12.sdk" "$b/login-items-rebuild"
llvm-objdump-19 --macho --bind --lazy-bind "$b/login-items-rebuild/login-items.macho"
```

Clang/LLD 19.1.7 produce the checked-in 14,216-byte executable (SHA-256
`77b96631d445e9dceaa0d37aba138c2a4500b3111e11a28328ade0d5ba9f2194`).
Pack it as record 20 with libSystem (21), Foundation (23), libobjc (24),
CoreFoundation (29) and CoreServices (31). `darwinrun login-items` must print
`Session login items: PASS` followed by `darwin: process exit 0` on each launch.
The test fills all 64 shared CF slots, observes allocation refusal, recycles one
slot 256 times, and uses the original snapshot as an NSArray after all list
handles have been released. Its limits and negative inputs are tests of Space,
not claims about running this client on macOS.

Provider pairing: `CSV3` has 13 exports and its tag at byte 120. The list
exports need CF's `LSL1` at `0x98c`; the adjacent pointer at `0x990` is private
to these guest providers. Older `CSV1`/`CSV2` rows remain meaningful for their
existing APIs. A signed Spectacle lookup of the read symbols is not a successful
run of the helper: the executable eagerly imports the unsupported writer too.
