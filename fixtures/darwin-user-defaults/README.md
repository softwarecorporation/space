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

The script compares all four Mach-Os byte for byte and checks that both
lifetime fixtures bind the pool push and pop to libobjc. In the linked QEMU harness,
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

## Worker lifetime and packaged XML

`return-worker.macho` queues a block on the default global dispatch queue and
checks that its `NSThread` is not the main thread. Each context reads a
different immutable data value from standard defaults, under its own
`@autoreleasepool`. The client checks each byte only while the corresponding
entry still owns it. After removal it only counts fresh `CFDataCreate`
allocations (at most 65 attempts, releasing every probe):

| Checkpoint | Free CF slots |
| --- | ---: |
| Before touching defaults | 64 |
| Main read and removed its entry; worker entry and its data still exist | 61 |
| Worker read its value and waits; main removed the worker entry | 62 |
| Main drained its pool; worker still waits inside its pool | 63 |
| Worker drained its pool | 64 |
| Worker completed 128 more store/get/remove/drain cycles | 64 |

Only after the last count does the worker open `Defaults.xml` using a file
URL and `initWithContentsOfURL:options:error:`. It selects `/defaults/preference`
and compares the single node's name with `preference`. The URL and XML objects
are never part of the capacity budget. `--space` and the initial 64-slot
check keep the fixture from writing native defaults on macOS.

The SDK executable directly imports only libobjc, Foundation, CoreFoundation
and libSystem. XML2 is a **provider dependency** of XML Foundation, not a
fifth Mach-O import. `rebuild.sh` checks the four load commands and the binds
for dispatch, autorelease pools, defaults, URL, CFData, XML document and thread.
Those are host checks; run the package to test ownership and parsing.

From the linked QEMU harness, with `BUILD_DIR` containing the providers:

```sh
f="$SPACE_DIR/fixtures/darwin-user-defaults"
app="$BUILD_DIR/defaults-worker-bundle/Reader.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Reader</string></dict></plist>' > "$app/Contents/Info.plist"
cp "$f/return-worker.macho" "$app/Contents/MacOS/Reader"
cp "$f/Defaults.xml" "$app/Contents/Resources/"
run_linked defaults-worker "$app" 'darwinrun defaults --space\ndarwinrun defaults --space\n' \
  "21:$BUILD_DIR/libsystem.bin" "23:$BUILD_DIR/foundation-xml.bin" \
  "24:$BUILD_DIR/libobjc.bin" "29:$BUILD_DIR/corefoundation.bin" \
  "43:$BUILD_DIR/xml.bin" --bundle-resource Defaults.xml
```

This graph uses XML Foundation (XFD2/FXW1), counted libobjc (OWR1/PRV1),
CoreFoundation (CFW1), and XML2 (XMW1), with no other library mapped. The
bundle metadata and selected XML bytes are resources, not libraries.
Expected transcript **per launch**:

```text
space> darwinrun defaults --space
NSUserDefaults worker: separate pools freed one slot each; reused 128 reads; XML selected preference
darwin: process exit 0
```

With the resource omitted, the initializer fails and the client exits 10.
Exit 11 means the selected node count or name was wrong. Neither result is
the loader's before-entry refusal on the earlier kernel.

## Registration domain

Package `registered.macho` with the same providers as `return-lifetime.macho`.
Run `darwinrun defaults --space`, then `--space-full`, `--space-invalid`, and
`--space` again without rebooting. Expected exits: **0, 127, 127, 0**.

The SDK client registers two keys, mutates and releases the source dictionary,
and checks explicit-value precedence, removal restoring the fallback, and
isolation from a named application's CFPreferences. It re-registers one key
128 times; the other is still an array. A CF Copy of that array remains usable
after replacement and pool drain. Its final release frees the last CFData
child's slot (60 available before release, 61 after). Relaunch starts empty.
With every slot occupied, replacing a Boolean still works; adding a new key
refuses. The invalid-value mode checks that an NSUserDefaults instance is not
accepted as a property-list value.

Registration is volatile. Each distinct registered key costs one of the
activation's 64 shared CF slots, besides the storage for its values. A reader
pins the old binding while taking ownership outside the slot lock; an
overlapping writer may need a spare slot. Registration snapshots a mutable
input dictionary. Values must be immutable within the supported plist subset:
CF Booleans, numbers, dates, immutable data, literal or owned CF strings,
and Foundation's owned immutable arrays and dictionaries of those values.
Registration accepts up to 64 entries, 256 value visits, eight nested levels,
and 32 array elements; scalar application literals copied to CF-owned strings
must fit its existing 1023-byte ASCII representation. Unknown classes and
mutable children refuse, rather than being retained as if immutable. Keys can
be image literals or owned CF strings (including keys made by the plist reader).
The existing explicit-write and notification APIs are unchanged; registration
does not persist a domain or send KVO notifications.
