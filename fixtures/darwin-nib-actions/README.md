# Preflight a nib action without sending it

```sh
bash fixtures/darwin-nib-actions/check.sh "$MACOSX10_12_SDK" "$SPECTACLE_NIB" \
    "$KERNEL_BIN" "$DARWIN_PROVIDERS" "$out"
```

`darwin_nib_preflight_actions` takes the same archive bytes, decoded plan and
loader-validated selector sections as the [outlet preflight](../darwin-nib-binding/).
Both resolve **all** required classes before checking individual connectors.
An action result distinguishes the archived source (where the action belongs),
the sender that fires it, and the target that implements the selector. Each has
a UID and a guest `Class`. A button-cell connector keeps its cell UID but sends
its parent button; an inline submenu action sends its menu item to the submenu,
not the reverse. Inline links have no connector UID, so errors identify the item.

Only a single `name:` argument is in this nib profile. An explicit target needs
an instance method (possibly inherited) with the x86_64 `void(id)` action ABI:
`v24@0:8@16` or its compact `v@:@` spelling. The argument encoding proves an
object ABI, not a callback's application-specific expectations about its sender.
The selector must exist unambiguously in the supplied guest method-name sections.
No class/instance messages, target or action setters, callbacks, responder lookups
or allocations are needed to build the table. Failure leaves the entire output
untouched, even when earlier links passed.

`NSApplication`'s SDK `sendAction:to:from:` accepts a nil target. A plan-level
zero target on an ordinary control action preserves that choice (`target_class`
is `Nil`); it does **not** prove a suitable responder exists. At dispatch time
use the actual sender and let AppKit find the current responder and check its ABI.
An absent nonzero UID, unresolved class or missing explicit method is never
converted to nil. The current archive reader requires explicit target objects.
This does not add decoding of First Responder placeholders or a full window
responder chain. An inline link always requires its owned submenu.

## Original Spectacle 1.2 archive

The release has 26 control connectors, one inline action and **no nil action
targets**. `NSSource` identifies the action source, `NSDestination` the receiver:

| Archived source → target | Count | Selector evidence |
|---|---:|---|
| `NSMenuItem` → `SpectacleAppDelegate` | 21 | Release executable method metadata: `v24@0:8@16` |
| `NSButtonCell` → `SpectacleAppDelegate` | 1 | `openSystemPreferences:`, same encoding; owning control is `NSButton` |
| `NSMenuItem` → `SUUpdater` | 1 | Sparkle binary: `checkForUpdates:`, same encoding |
| `NSMenuItem` → `NSApplication` | 2 | `terminate:` and `orderFrontStandardAboutPanel:` |
| `NSButton` → `NSApplication` | 1 | `terminate:` |
| `NSMenuItem` → owned `NSMenu` (inline) | 1 | SDK `-[NSMenu submenuAction:]` takes one object and returns void |

The SDK probe reads the pinned original nib from packaged Resources. Full-plan
preflight stops at the application delegate missing from the **probe**, before
publishing actions. Separate subsets retain the original UIDs, labels and target
classes: both Quit routes resolve without sending `terminate:`. The About and
inline submenu actions resolve on `NSApplication` and `NSMenu` without a send. The cell
route resolves the source `NSButtonCell` (UID 185) and its owning `NSButton`
(UID 182), then stops at the missing `SpectacleAppDelegate` (UID 9). The
[button-cell guest](../darwin-button-cell/) exercises the live sender separately.

## SDK controls and integration

Two SDK Mach-Os use different compiled selectors. After preflight they send one
explicit action with a live `NSMenuItem` and a nil-target action with a live
`NSButton`. The latter reaches a delegate installed **after** preflight. Wrong
return/argument types, unknown spelling, malformed arity, dangling target and
duplicate sender all refuse without modifying a sentinel buffer. A separate
activation with synthetic UIDs registers a client callback on `NSMenu`: it
checks the positive inline route and rejects a nil or unrelated submenu. That
registration is absent from the original-archive check and is not a provider
implementation of submenu behavior.

Hold outlet and action outputs privately until **both** preflights pass. Before
installation, match actual instance classes against the plan and keep metadata
stable. Target/action ownership, sender installation APIs, lifecycle and
event-time responder routing remain AppKit responsibilities. Neither this test
nor resolving a selector starts Spectacle or creates its window.
