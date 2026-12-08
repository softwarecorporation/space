# Framework-owned nib delegates (macOS 10.12 SDK, x86_64)

```sh
mkdir -p "$out/providers"
source scripts/darwin-providers.sh
build_darwin_providers "$out/providers"
bash fixtures/darwin-framework-delegates/check.sh "$SDK" "$SPECTACLE_NIB" \
  "$KERNEL_BIN" "$out/providers" "$out/run"
```

The SDK Mach-O reads the pinned original Spectacle nib from packaged Resources.
The two framework classes publish ordinary ObjC2 properties and instance
methods; there is no delegate-name exception in the nib binder.

| Receiver | `property_getAttributes` | Behavior |
|---|---|---|
| `NSApplication` | `T@"<NSApplicationDelegate>"` | Assign. No retain on assignment or load, no release on replacement, no zeroing. The owner must clear it before using the application after its delegate dies. |
| `NSMenu` | `T@"<NSMenuDelegate>",W` | A weak-compatible target is not retained by the menu. Its last release makes the getter return nil **before** `dealloc` runs. A live getter pins through the caller's autorelease pool. |

`NSMenu.h` also documents assign fallback for weak-incompatible delegates.
This implementation honors an explicit, correctly typed `allowsWeakReference`
returning `NO`. Registration otherwise requires the selected libobjc's counted
OWR1 hook. It accepts root-counted objects and registered immortal classes;
unsupported custom retain/release behavior, table exhaustion or a missing hook
must not silently downgrade a live weak reference to a raw pointer. This is not
a general Objective-C weak-storage API. A guest autorelease pool is required
when reading a live counted weak delegate.

The menu owns a subscription, not its target. Accessors synchronize its slot;
replacement, clearing and menu teardown forget the old subscription. Neither
the opt-out message nor the autorelease message runs under the slot lock.
The MRC probe observes deallocation directly, compares nonzeroing pointers
without messaging them, and exercises 26 pairs of distinct delegates—more
than the 24 OWR1 slots—to catch leaked subscriptions. A separate activation
exercises unsupported ownership and must exit 127.

**Release boundary.** In the unmodified 54-object plan the owner’s
`NSFontManager` resolves, including its `+sharedFontManager` method. Both the
full plan and the isolated pair of real `delegate` links stop at the decoded
application delegate. Its archived class, `SpectacleAppDelegate`, is absent
from this SDK executable, not from Spectacle. The [font-manager fixture](../darwin-font-manager/)
checks the manager’s shared identity and font behavior separately. A separate
positive control keeps the original connector labels, owner/menu identities
and shared destination UID, but gives that destination a compiled SDK class
adopting both protocols. The binder resolves the two distinct receiver classes
and the common setter selector. A class adopting only `NSApplicationDelegate`
is refused at the menu connector, without publishing any setters. Neither control launches Spectacle, installs
its delegate or establishes that all 24 outlets can be connected.

**Integration.** Keep the release delegate alive independently; neither
outlet owns it. Actual launch still needs the client class and registered SDK
protocols, not just their names in a property string. Spectacle's delegate
declares an ARC `.cxx_destruct` with strong ivars. The [ownership client](../darwin-arc-ownership/)
exercises compiler-emitted strong-ivar teardown, independently of the release app.
