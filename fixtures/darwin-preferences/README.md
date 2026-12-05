# Per-launch CFPreferences

`preferences.macho` is an x86_64 C client built against the macOS 10.12 SDK.
It calls `CFPreferencesSetValue`, `CFPreferencesCopyAppValue` and
`CFPreferencesSynchronize` with explicit app IDs emitted by Clang as `CFSTR`
literals. Writes and synchronization use `kCFPreferencesCurrentUser` and
`kCFPreferencesAnyHost` in the normal launch.

The normal launch starts with two empty domains. It writes a Boolean, reads it,
overwrites it, and stores the opposite Boolean under the same key in the second
domain. Under a second key it stores immutable CFData and releases the Create
reference. Synchronization must return false: linked guests have no writable
preferences backing. The pending data must still be readable, and its first Copy
reference must keep the original byte intact through 128 write/remove cycles.
Each new Copy reference must also survive removal, while the removed key reads
as absent. The client checks both Booleans and leaves them set. The next normal
launch must find neither, including the value in the domain it tried to sync.

The same client calls `CFStringGetCStringPtr` on `CFSTR("enabled")` for ASCII
and UTF-8. Each repeated call must return the same borrowed pointer for its
encoding; both must still read `enabled` after calls on other literals. UTF-16
and ISO Latin-1 requests must return NULL. For Clang's UTF-16 literal `é🚀`,
neither ASCII nor UTF-8 can borrow bytes. The `CFStringGetCString` UTF-8
fallback must write `c3 a9 f0 9f 9a 80 00` into seven bytes and return false
with only six. Only then does the client print `CFPreferences: PASS`.

`scripts/check-foreign-syscalls.sh` checks five launches in one QEMU boot:
two successes, `wrong-user`, `wrong-host`, then success. Each negative mode
names the scope it is about to try, then calls the same setter with either a
named user or a named host. Space must exit 127 at that call. If the call
returns, the client exits 11 or 12, respectively. This refusal and per-launch
reset describe Space, not macOS.

## Rebuild

Use Clang, LLD and llvm-objdump 19.1.7 with the [sparse macOS 10.12 SDK
checkout](../darwin-appkit/README.md#rebuild-and-inspect) pinned at
`041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-preferences/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/preferences"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/preferences/preferences.macho"
```

Only CoreFoundation and libSystem are linked. The rebuild checks the three
preference and two string function binds, the four singleton/scope GOT imports and the
`__cfstring` class bind, then compares the image byte-for-byte with the fixture
(13,856 bytes; SHA-256 `6f9a8b0869d61e86b662831e5501ac52794a31923a2db53bbaa126a47b5c6e66`).
