# NSUserDefaults SDK clients

`user-defaults.macho` is the original preference-sharing fixture.
`return-lifetime.macho` separately tests `objectForKey:` result ownership
using the public macOS 10.12 SDK. This second test measures the bounded CF
object pool in a Space activation; its 64-slot expectation is not a macOS API
guarantee. It requires `--space` and checks capacity before touching defaults.

Inside a real `@autoreleasepool`, the client stores two different one-byte
CFData values and releases both creator references. It checks the returned
objects and their bytes while the entries still exist. After removing both
entries it never uses either result again. Instead it allocates ordinary
one-byte CFData objects until allocation fails: 62 fit. It keeps all 62 alive
across pool drain. Exactly two more allocations must now succeed; a third
must fail. Neither address reuse nor a dangling pointer is part of the test.

Outside the pool, 128 successive store/get/remove cycles each use fresh data.
After every removal, exactly 63 slots must be free before the next lookup:
one data result is still pinned. A missing-key lookup must free that slot.
A Boolean lookup must also release the pin, leaving all 64 slots available
after the flag entry is removed. The printed success line is unchanged.
The client is single-threaded and uses no private entry points or counters.

## Rebuild and run

From the Space repository root:

```sh
bash fixtures/darwin-user-defaults/rebuild.sh \
  .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk \
  .amp/in/orb-backup/defaults-return-fixture/rebuilt
```

The script compares both Mach-Os byte for byte and checks that the lifetime
fixture binds the pool push and pop to libobjc. In the linked QEMU harness,
package `return-lifetime.macho` in record 20 with libSystem (21), Foundation
(23), libobjc (24) and CoreFoundation (29). Expected transcript per launch:

```text
space> darwinrun defaults --space
NSUserDefaults: pool drain freed two data slots; unpooled reads held at most one
darwin: process exit 0
```

On the previous borrowed-return implementation this fixture exits 6: the two
slots were not both reserved before drain. Exit 7 indicates the wrong number
became available at drain; exit 9 means the unpooled data getter did not hold
exactly one slot after removal.
