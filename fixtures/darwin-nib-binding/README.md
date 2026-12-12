# Guest outlet preflight

```sh
bash fixtures/darwin-nib-binding/check.sh "$MACOSX10_12_SDK" "$SPECTACLE_APP" \
    "$KERNEL_BIN" "$DARWIN_PROVIDERS" "$out"
```

`DARWIN_PROVIDERS` is the output of `build_darwin_providers`. The check compiles
two ARC Mach-O clients and boots each in QEMU. Serial logs are in
`$out/{envelope,mailbox}/serial.log`. It also compares the pinned Spectacle 1.2
and Sparkle binaries with the release nib using `llvm-objdump-19` and `plistlib`.
It neither imports source from the app nor runs its executable.

## What AppKit can use

`darwin_nib_preflight_outlets` in [the binding header](../../services/darwin-nib-binding.h)
takes the complete [startup plan](../darwin-nib-plan/README.md), its immutable
archive bytes, and loader-validated guest method-name sections. It resolves
every required class, including action targets, before examining outlet links.
A successful result publishes a list of `(source UID, destination UID, receiver
Class, value Class, SEL)`. Failure identifies the offending object or connector
UID and leaves the entire supplied output unchanged. No class or instance
messages are sent during preflight.

Use this only in one activation with stable metadata. Supply the complete set
of applicable `__TEXT,__objc_methname` sections; this fixture uses linker
section boundaries for its one SDK image. The guest has no `sel_registerName`.
Missing or ambiguous spellings are not usable selectors. Neither an archive
string nor a generated C string is a selector. The bounds are 208 objects, 192
links, four name sections totalling 256 KiB, 120-byte ASCII keys, 255-byte type
names and 64 superclass steps. The binder is downstream of the archive parser,
not a validator for arbitrary pointers or a replacement for the loader.

The SDK's `NSKeyValueCoding.h` specifies `set<Key>:` before the compatibility
spelling `_set<Key>:`. A found method must have the x86_64 object-setter ABI
`v24@0:8@16`; a wrong signature is not a reason to try an ivar. The winning
property must also describe the accepted class and/or one protocol. `@` alone
does not distinguish a window from a menu item. Setter lookup, property lookup,
value subclassing and inherited protocol adoption all use guest runtime metadata.
Unconstrained `id`, read-only or custom-accessor declarations, unknown encodings,
multiple protocol qualifiers and missing class/protocol metadata fail closed.
Property ownership is left to the actual setter, not reproduced by the caller.

Only after confirming both setter methods absent can preflight identify a
candidate ivar (`_key`, `_isKey`, `key`, `isKey`, in that order). It never
writes one. An optional **separate** `darwin_nib_query_direct_policy` call
executes `+accessInstanceVariablesDirectly` if the winning class method has
the correct `BOOL` ABI. It distinguishes YES, NO and missing/incompatible
policy. This is deliberately outside preflight: application code can have side
effects. A positive result does not supply an ivar type or ownership barrier.
The diagnostic probe never writes a candidate. In main-nib activation only,
AppKit checks `ivar_getTypeEncoding` against the destination class, queries
the policy outside archive mapping and uses `object_setIvar` for ownership.
The connected SDK guest tests inherited YES, overridden NO and wrong type.

## Evidence and remaining gates

* In each guest a synthetic plan binds two inherited ARC setters to two distinct
  `Letter` instances. One property requires `Parcel`, the other `id<Delivery>`;
  `Letter` inherits both its class compatibility and its protocol adoption.
  The second build renames `envelope` to `mailbox` and reorders both object and
  connector tables. The client checks all actual instance classes before any
  send and reads both values back afterwards.
* A valid write that would change the first property is followed by an invalid
  link. Incompatible classes/protocols, a scalar setter, unconstrained `id`, a
  setter without a property, an unknown selector, absent ivar, inherited direct
  ivar, missing class and out-of-bounds label all leave the previous actual
  values and a sentinel output unchanged. Policy counters prove that preflight
  did not execute the overrides. Separate SDK calls observe inherited YES,
  overridden NO and unsupported policy.
* The host audit matches all **24** release outlet edges: 22 delegate-owned
  typed strong setters (one `NSWindow`, one `NSMenu`, 20 `NSMenuItem`), with
  matching eight-byte ivars at offsets 88–256, plus `delegate` on `NSApplication`
  and `NSMenu`. The release delegate declares both delegate protocols. The SDK
  specifies `assign id<NSApplicationDelegate>` versus `weak id<NSMenuDelegate>`;
  the two contracts are not interchangeable. Sparkle's `SUUpdater` implements
  `checkForUpdates:` as an action, not an outlet. The fixture did not invoke any
  release setter or Sparkle action.
* Each guest also reads the original nib from packaged Resources and preflights
  its 54-object, 51-link plan. The owner’s `NSFontManager` resolves to the SDK
  class and exposes `+sharedFontManager`. The refusal UID matches the decoded
  application delegate; its archived class (`SpectacleAppDelegate`) is absent
  from these test executables. No setters are published or applied. This does
  not identify a missing class in Spectacle’s own process. The [delegate
  fixture](../darwin-framework-delegates/) tests the two framework setters;
  the [font-manager fixture](../darwin-font-manager/) exercises the singleton.

For startup, AppKit must supply the complete provider graph,
validate actions and object lifecycles, then
map every UID to its actual instance and match **all** exact receiver/value
classes before dispatching any checked setter. Successful setters are ordinary
application code, not an atomic transaction or a guarantee they cannot throw.
This fixture does not change the delegate-only `NSApplicationMain` gate.
