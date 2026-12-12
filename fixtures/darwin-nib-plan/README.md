# Startup graph preflight — not an application launch

```sh
bash fixtures/darwin-nib-plan/check.sh "$MACOSX10_12_SDK" "$SPECTACLE_RELEASE_NIB" "$KERNEL_BIN" "$LIBSYSTEM_BIN" "$out"
```

The host check writes `$out/release-rows.tsv`: one row per archived UID with
its class or value, role, parent or connector endpoints, and **every incoming
UID edge**. All 434 rows in Spectacle 1.2's original 17,432-byte main nib are
reachable from `IB.objectdata`. Their roles are:

| Role | Rows | What the consumer gets |
|---|---:|---|
| Root and owned objects | 54 | 5 custom objects, 2 menus, 35 items, 1 window template, 1 content view, 5 controls and their 5 cells. Each retains its own archive identity. |
| Connectors | 50 | 24 outlets and 26 actions. The submenu item's inline action is a **51st link**, not another archive row. |
| Class descriptors | 21 | Exact archived class and superclass chains validated. Not live instances. |
| Auxiliary records | 55 | Object data (1); arrays/sets (12); localizable strings (31); named image resources (3); fonts (4); colors (4). |
| Scalar rows | 254 | Nil (1), strings (149), editor OID integers (104). Editor OIDs are not UIDs. |

The root is the archived `NSApplication` owner (2); the second `NSApplication`
custom object (319) is **not** the root. `NSFontManager` (321),
`SpectacleAppDelegate` (9) and `SUUpdater` (268) are separate class requirements.
The root and status menu each have a `delegate` outlet. The delegate has 22
other outlets, including the `accessiblityAccessDialogWindow` window template
(archived spelling). The updater is the target of `checkForUpdates:`; the
Preferences button's **cell** sends `openSystemPreferences:` to the delegate;
the Quit **button** sends `terminate:` to the owner. Archive numbers here are
observations, never dispatch constants.

## AppKit handoff

Build `services/darwin-nib-reader.c` with `SPACE_NIB_STARTUP_PLAN` and include
[`darwin-nib-plan.h`](../../services/darwin-nib-plan.h). `darwin_nib_startup_plan`
checks the keyed archive in memory, then publishes one `darwin_nib_plan`. On
failure the output remains byte-for-byte unchanged. No class lookup, allocation,
outlet writes, action sends, `awakeFromNib` calls or singleton decisions occur.

The caller supplies disjoint, stable archive bytes and a writable plan. Text
slices borrow the archive until copied. Object enumeration is **not** a
construction order. Key runtime objects by UID, check each class and binding,
then connect the graph. `parent` means the UID from the ownership map, not an
Objective-C pointer. `ordinal` is an index for ordered menu items or subviews;
otherwise it is `~0u`. Cell values hold the title or image resource name;
controls hold geometry and enabled state. Preserve the connector's exact source
UID (a cell and its control are distinct). A single implementation object may
only stand in for multiple UIDs when the consumer has an explicit singleton
contract. `NSOidsKeys/Values` must form a bijection over objects and connectors;
their editor identifiers are validated but not carried into the materializer.

This profile is a preflight of **startup identities and connections**, not a
general `NSKeyedUnarchiver`. Limits are 1,536 keyed rows, 208 objects, 192 links,
bounded integer geometry and the profiled class/field shapes. Text is printable
ASCII except for UTF-16BE menu item titles and the supported key equivalents.
`Dense.nib` fills both identity and link tables, reverses archive UIDs and
checks a connection beyond slot 127 in QEMU. The host oracle checks every
endpoint and rejects one extra object or link without publishing a partial
plan. A separate UID bitmap tracks editor identities so all eight bits of an
ownership slot remain available. UIDs fit in 16 bits; archive byte offsets,
signed tags and geometry retain their full width.

A button cell's `NSKeyEquivalent` may contain a single Return. Each window
may have at most one such button. A menu item's `NSKeyEquiv` may instead
contain Backspace. Neither control character is valid in ordinary text.

`Return.nib` pairs Return with a momentary button's `NSNormalImage`. The
guest checks `NSRefreshTemplate` in the cell's `on_image` slice. The image
must be a named `NSImage` resource and cannot coexist with `NSAlternateImage`.
No lookup or drawing follows from that name. The reader also checks RGB
metadata as three space-separated decimals from 0 through 1 and a final NUL.
The outline accepts typed grid and background colors and an explicit `$null`
string for each absent delegate or data source. Live receivers are refused.

Sloth's switch cells share an `NSButtonImageSource → NSObject` auxiliary
record through `NSAlternateImage`. Its sole payload is `NSImageName` pointing
to `NSSwitch`. The button flags must be `0x48385100, 2`, cell flags
`0x04000000` (off) or `0x84000000` (on), and `NSCellFlags2` `0x20000`.
Both key and alternate title must be empty. Only these controls may omit
`NSHuggingPriority` among buttons. The **cell**, not the control or shared source, carries
`nib_plan_switch` and, if on, `nib_plan_checked`. Spectacle push buttons
retain their font alternate and separate flag profile.

`NSSearchField` and `NSSearchFieldCell` have separate owned identities.
The cell's `value` holds the initial text and `key` holds its placeholder.
The supported search flags are the four bytes `06 00 00 00`. The internal
search and cancel buttons must target that same cell and name their respective
private selectors. Neither is a dispatchable link. The cancel button's
accessibility override must pair `AXDescription` with a string and
`NSAccessibilityEncodedAttributesValueType` with integer 1. Reading this
metadata grants no accessibility authority.

A gray `NSColor` (space 3) retains `NSWhite` and may carry **both**
`NSComponents` (1–64 bytes of data) and `NSCustomColorSpace`. The latter
references `NSColorSpace → NSObject` with `NSID` 9, `NSModel` 0 and `NSICC`
pointing to `NSMutableData → NSData → NSObject`. Its `NS.data` must contain
132–65,536 bytes. The big-endian length at offset 0 must equal the data size,
bytes 12–23 must be `mntrGRAYXYZ ` (including the space), and bytes 36–39
must be `acsp`. The big-endian count at offset 128 must leave room for that
many 12-byte tag entries after byte 131. This checks the envelope only, not
tag contents or color conversion.

Nonempty visible-window/accessibility lists, unfamiliar classes/fields,
bindings, parent cycles, missing/duplicate memberships and ambiguous connectors
are refused. Style metadata (e.g. fonts, grays, hugging priorities and drag
types) is not materialized; localization uses the archived default string.
There is no lookup of arbitrary dynamic custom classes here: the plan reports
their concrete names. Failure to resolve those names, valid outlet writes,
or target selectors must still stop AppKit **before launch**. The existing
delegate-only startup API is unchanged and rejects the release graph.

## Evidence

The host oracle compares every planned UID, parent, menu/view order, concrete
custom class, title/key/image name, geometry and connector against `plistlib`.
It repeats this after permuting every non-nil UID, reversing membership and
connection tables, and changing class names, a frame, a title and a selector.
Reachable drag-type strings expand the graph to 513, 1,299 and 1,536 rows in
both UID orders without changing the 54 objects or 51 links. The reader reuses
the same scratch bytes for classification, traversal and ownership. It rejects
1,537 rows, detached rows, invalid UIDs and duplicate high connector/OID keys.
Malformed copies cover ownership cycles, duplicates, unsupported reachable
classes/fields, invalid endpoint classes, broken cell/view/submenu relations,
and corrupt auxiliary records. They must all leave a sentinel plan untouched.
`Switches.nib` adds eight Sloth-style controls to Spectacle's Return-key
graph. Directories and Regular Files are checked. The host tests both UID
orders; `BadSwitch.nib` changes a non-state bit in a checked cell.
`Search.nib` adds a field and cell to that graph, bringing it to 72 objects
and still 51 links. `BadSearch.nib` redirects the internal search button to
the field instead of its cell. The guest checks rejection before publication.
`Boxes.nib` adds two `NSBoxSeparator` views in the last two subview slots
(74 objects, 51 links). Their shared title cell has no control view and never
becomes a binding endpoint. The host also checks reversed UIDs, invalid box
types, nonempty subviews, wrong title classes and detached title cells.
`Scroll.nib` adds a scroll view, content clip, empty outline, header and
two scrollers (60 objects, 51 links). The header inherits the private
header clip's visual ordinal, but its editor parent is the scroll view.
The private clip and corner never become outlet endpoints. The SDK probe
checks all six frames, owners and positions. `BadScroll.nib` points the
header at the wrong table and must leave the entire output untouched.
AppKit materializes these views, including the private clip and corner,
without giving the private views outlet identities. No scroller action is
sent during preflight.
`ScrollOutlets.nib` connects the header to a submenu, the outline to a
top-level menu, and its delegate and data source to the controller. The
host checks all four endpoints in both UID orders and rejects duplicate
outlets, incorrect labels, owners and mismatched endpoints.
`Column.nib` adds one `NSTableColumn` and its data cell (62 objects,
51 links). The header cell supplies the title and the column supplies the
identifier. Neither the header cell nor the ascending `compare:` sort
prototype is a binding endpoint. The reader checks positive, ordered
widths up to 32,767 and a single identifier as the sort key. No comparison
runs while the archive is mapped.

`Reusable.nib` adds one keyed cell template (at most 64 KiB) to that column.
The nested reader has an independent UID table and cannot load another nib.
It checks the `NSObject` owner, application placeholder, cell identifier,
image and text subviews, their cells, two outlets and two version-2 value
bindings. The outer plan still has 62 objects and 51 links. `BadReusable.nib`
changes both the label and the path of the text binding to `objectValue.title`.
The SDK probe requires rejection without changing the caller's plan. This
preflight does not create a cell or send any binding messages.

`Prototype.nib` adds the editor's copy of the same row to the outer archive.
The column owns this copy, which has no reuse identifier. Both copies require
an image followed by a text field, their cells, two outlets and two value
bindings. The outer five objects and four connections must have valid editor
IDs. They do not appear in the 62 live objects or 51 launch links. The host
checks both UID orders and rejects a prototype shared with a live window,
a missing reuse map, and mismatched ownership, views or connections.

`Tree.nib` adds a root-owned `NSTreeController` and two outlets to the
original graph (55 objects, 53 links). Its three declared keys must be
distinct identifiers. Its children key is a single identifier, not a path.
The empty `_NSManagedProxy` belongs to one controller and cannot serve as
an outlet endpoint. The SDK probe checks both outlet directions. The launch
test refuses this graph because the reciprocal outlet alone does not say
which arrays the model supplies.

`TreeModel.nib` adds `contentArray: content` and `sortDescriptors:
self.sortDescriptors` on that same model. The connected guest reads the
result through its typed tree outlet. An outline is optional, but a model
with an `outlineView` outlet must also bind that outline to the tree.

`BoundTree.nib` combines the scroll hierarchy with the tree and its model.
The SDK probe checks the model and outline identities and three distinct
binding connectors. The host also reverses connector order and remaps UIDs.
It rejects a partial graph, duplicate binding, split model, wrong outlet,
wrong connector version or inconsistent label and key path. The tree keeps
the binding IDs separate from actions. The connected SDK guest exercises
the binding, while a client missing its setters fails before initialization.

`Popups.nib` extends the Return graph to 65 objects and 56 links. The class
swapper names a custom `NSPopUpButton` subclass with an empty menu and index
−1. The ordinary popup's cell owns a different menu. Its selected item must
belong to that menu and be the only item with `NSState=1`. The plan marks it
with `nib_plan_checked`. Every item, including the disabled separator, targets
the owning cell with `_popUpItemAction:`. These inline links do not install
submenus. `StandardPopups.nib` uses two standard controls and selects Write
at index 3. The [activation test](../darwin-application-main/) exercises this
variant and verifies that AppKit refuses the unresolved custom control.
`PopupDelegate.nib` connects the custom control's delegate to the controller.
The host checks both UID orders and rejects the same outlet on a stock popup.
`Gray.nib` extends the switch graph with a custom gray fallback modeled on
Sloth rows 69–74. The host generates a synthetic 4,456-byte, five-entry
envelope without copying profile data. It checks both UID orders, size limits,
exact tag-table fit and malformed variants. The plan still has 70 objects
and 51 links. These graphs do not establish support for Sloth's complete nib.
The SDK Mach-O checks original, permuted, Return-key, switch, search,
separator, popup, custom gray, 1,536-row and malformed resources inside QEMU;
`$out/plan-serial.log` records the result. It uses libSystem only and does not
run Spectacle, resolve `SUUpdater`, or prove `NSApplicationMain` startup.
