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

`kLSSharedFileListItemLast` is a borrowed virtual insertion position, not the
last member of the array. With no registration service, insert returns `NULL`
even for a valid list, append position and file URL. It does not take ownership
of the inputs. Neither the empty snapshot nor a failed insertion can supply a
real item for remove or resolve. Space returns `paramErr` for an invalid item;
resolve clears an optional URL output without releasing its prior value and
leaves optional FSRef storage untouched. The SDK specifies the output types and
ownership on success, not a particular status or buffer contents for these
invalid inputs. No operation consults the host session, writes a file, or
registers anything to run at login.

## Rebuild and run

From the repository root, rebuild the x86_64 client against the [10.12 SDK's
LSSharedFileList.h](https://github.com/phracker/MacOSX-SDKs/blob/041600eda65c6a668f66cb7d56b7d1da3e8bcc93/MacOSX10.12.sdk/System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/SharedFileList.framework/Versions/A/Headers/LSSharedFileList.h):

```sh
b=.amp/in/orb-backup
bash fixtures/darwin-login-items/rebuild.sh "$b/apple-cli/apple-sdks/MacOSX10.12.sdk" "$b/login-items-rebuild"
llvm-objdump-19 --macho --bind --lazy-bind "$b/login-items-rebuild/login-items.macho"
```

Clang/LLD 19.1.7 produce the checked-in 19,072-byte executable (SHA-256
`c72c399edc457ab7c7e693e6e4404ab4af8af913505afa0d724303637f76708d`).
Pack it as record 20 with libSystem (21), Foundation (23), libobjc (24),
CoreFoundation (29) and CoreServices (31). `darwinrun login-items` must print
`Session login items: PASS` followed by `darwin: process exit 0` on each launch.
The test fills all 64 shared CF slots, observes allocation refusal, recycles one
slot 256 times, and uses the original snapshot as an NSArray after all list
handles have been released. Its limits and negative inputs are tests of Space,
not claims about running this client on macOS.

The failure checks use a CFURL for the existing guest root, compare both
snapshots and seeds, and verify the URL and FSRef inputs survive. They refuse
to call insert unless the snapshot is Space's private empty array class.

Provider pairing: `CSV4` has 17 exports and its tag at byte 152. The list
exports need CF's `LSL1` at `0x98c`; the adjacent pointer at `0x990` is private
to these guest providers. `CSV3` remains the 13-export read-only profile.
The signed executable binds the three operation functions at lookups 304–306;
it next stops at `_NSBeep` in AppKit (308), before entry into the application.
