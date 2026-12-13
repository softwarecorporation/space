# LaunchProbe

The SDK-linked executable's `main` calls `NSApplicationMain(argc, argv)`.
The executable does not open files, choose a delegate, or call its lifecycle
methods. The provider reads the selected bundle's `Contents/Info.plist` and
main nib through guest file descriptors. It validates the reachable archive
graph before constructing the delegate, connects the decoded outlet, sends
`awakeFromNib`, and posts both launch notifications to the default center.

Rebuild with Clang/LLD 19 and the macOS 10.12 SDK:

```sh
bash fixtures/darwin-application-main/rebuild.sh "$SDK" "$out"
```

Package `20:$out/LaunchProbe.app` with provider records 21 (libSystem),
23 (Foundation), 24 (libobjc), 27 (AppKit) and 29 (CoreFoundation). The
normal bundle packager supplies both files in record 26. `darwinrun alias`
must print `launch: init`, `launch: awake`, `launch: will`, `launch: did`,
then `darwin: process exit 0`. Each method checks instance state. Both launch
callbacks check the notification name, sender, and installed delegate.
During delegate initialization, the probe queues a zero-delay selector, a
competing main dispatch block, and a second zero-delay selector. The target
and argument outlive their autorelease pool, then deallocate after the first
callback. The dispatch block verifies both deallocations. Only the final
selector exits successfully, after both launch notifications and the competing
block. `darwinrun alias positive` returns 16 after accepting an independent
request; it does not enter the drain. Without a timer grant it exits 127.
`darwinrun alias scalar` must print `scalar queued` and then exit
127 rather than call an IMP expecting a double with an object argument.

`bash fixtures/darwin-application-main/check-delayed.sh "$SDK" "$KERNEL_BIN" "$PROVIDERS" "$OUT"`
builds a second SDK client and boots both probes. The second measures 50 ms
and 150 ms callbacks against separate Mach SYSTEM_CLOCK reads; the later job
is submitted first. An hour-long request precedes ordinary ready work and is
canceled from a zero-delay callback. The client cancels multiple requests using
an equal but distinct argument, tests misses and checks both object lifetimes.
Supply a pre-change provider directory as argument 5 for mixed profiles. A sixth
argument tests a kernel built with just `cap-timer()` removed from `realm-grants`
in `run-supervisor`: it must refuse positive delay but still deliver zero delay.

The optional third argument to `rebuild.sh` selects an archive variant; all
use the same executable:

| Variant | Expected result |
| --- | --- |
| `large` | Same delegate launch with the binary plist offset table beyond byte 65,536. |
| `renumbered` | Same launch with different UIDs, explicit child/owner arrays, and an unreferenced row. |
| `other-object` | A second owned object is a menu. Exit 127 before `launch: init`. |
| `other-outlet` | A second live outlet requires `mainMenu`. Exit 127 before `launch: init`. |

This generated archive exercises the **delegate-only** profile. Startup accepts
a cold `NSApplication` main-context launch and a root or `Base.lproj` nib
resource. AppKit maps Info.plist (up to 24 KiB) and the nib (up to 1 MiB)
read-only through guest file descriptors. The XML profile accepts UTF-8
strings, booleans and string arrays. The nib name remains a single ASCII
component. The serial gate corrupts a four-byte scalar after packaging and
checks refusal before `init`. This probe does not exercise windows or input.

## Full main-nib connections

With the optional sixth argument `Assets.car`, `startup` marks the search
window visible in the nib. The delegate returns without calling `runModal`.
The driver checks denial without display metadata or a focused loan, then
uses `darwinrun --display-info --focused-work-surface launch startup`.
It types before clicking, checks the guest delegate's edit, clicks Quit,
relaunches and cancels a press outside the window before using Space to quit.
This is the SDK executable with a modified archive, not a release app.

```sh
bash fixtures/darwin-application-main/check-connected.sh "$SDK" "$SPECTACLE_NIB" \
    "$KERNEL_BIN" "$DARWIN_PROVIDERS" "$out"
```

The second SDK executable calls the same `NSApplicationMain` with the original
Spectacle 1.2 nib. In `awakeFromNib` its ARC delegate verifies both delegates,
22 more typed outlets, and all 27 action links against live objects. After both
launch notifications it dispatches menu and button actions, including Quit.
The suite also renumbers the UIDs and reverses the ownership/connection tables.
A bad action ABI, incompatible outlet, missing class, or absent target method
must exit 127 without reaching the delegate initializer or window setter.

`lock` replaces the Preferences control with the 20×20 image-only button
profile from Sloth cell 94. The guest checks that clicking preserves both
on and off states. Pass Spectacle's `Assets.car` as the sixth argument with
catalog-enabled providers and `zlib.bin` to exercise the modal window too.
QEMU checks denied loans, the lock glyph, keyboard and pointer delivery,
Quit and focus reset after relaunch. The dialog background comes from the
fixture's catalog. This does not launch Sloth or authenticate a user.

`progress` inserts the NSProgressIndicator shape from Sloth MainMenu.nib UID
274 above the dialog's image view. Its typed `progressIndicator` setter
must receive that same subview before `awakeFromNib`, which checks the frame,
both styles and that a hit passes through the stopped spinner to the image.
It resizes the content view with four flexible margins, then with a flexible
width. In `startup` the guest starts a spinner before returning from launch.
The QEMU driver checks its movement before typing and its absence after the
search delegate stops it and returns from the application picker.
The same guest replaces and clears the Refresh button's tooltip without
changing either menu item tip. `popups` checks independent tips on the empty
and populated controls. `initial-first-responder` clears the search field's
tip without changing its menu template. `bad-progress` changes `NSpiFlags`
from 28686 to 28687, `bad-help` requests an external help file, `duplicate-help`
and `duplicate-button-help` give one destination two markers, and
`cell-button-help` targets a cell instead of its view. Each invalid archive
must exit 127 before delegate initialization. These
runs need no Sloth executable, animation, or modal presentation.

`disclosure` routes a menu item through `performClick:` to the bound button.
The guest checks the button is the callback sender and observes the new
default before a direct click reverses it. `cell-disclosure` targets the
cell instead, and `setter-disclosure` requests `setTarget:`. Both must fail
before `init` even though the setter also takes one object argument.

`tree-binding` connects a tree controller to the delegate's two array getters.
At `awakeFromNib` the guest checks a nested file's identity, replaces the
process list and sorts it with its own comparator. After launch it removes
the sort and checks that the original array order returns. `bad-abi-tree-binding`
uses the same archive with a Boolean sort getter and must stop before `init`.

`scroll` checks the eight frames and visual parents, both clips' documents,
the five ordered children and the reciprocal outline and header links.
`outline-binding` also expands and collapses the parent, checks the leaf's
level and row, and rejects stale items after replacement and sorting.
`bound-tree` uses the same archive without the typed setters and must fail
before `init`.

`column` looks up the outline's `children` column by identifier and index.
It checks the reverse table link, `Processes` title, widths (40 minimum,
845 current, 10000 maximum), and ascending `name` sort prototype. Looking
up the sort key as a column identifier must return nil and index −1.

The popup checks extend the Return-key archive. `popups` also builds two
subclasses against an opaque declaration of the real `NSPopUpButton`.
Offsets 8 and 16 must move to 184 and 192. The guest checks reflection,
then writes both fields and changes selection without losing either value,
the menu or the cell owner.
`popups` verifies two distinct standard controls, an empty menu and a
non-first selection before launch. After launch, the client dispatches Read
through the menu, checks that the control sends itself, then tries the disabled
separator. Removing an item and replacing the menu clear the private cell
targets without detaching the remaining items. `popup-outlet` connects the
populated control to an existing submenu. The client has no `setMenu:`
selector of its own. It verifies submenu identity, parent and selection in
`awakeFromNib`, then dispatches an action through the shared submenu.
`popup-binding` binds the populated cell's `selectedValue` to the shared
defaults controller. The guest checks that Write leaves the key unset,
setting Any changes the selection without dispatch, and selecting Read
updates `stringForKey:` before the delegate runs. The separator leaves Read
unchanged. A view source, mismatched label or duplicate binding must fail
before `init`. `swapped-popup` requires the missing `VolumesPopUpButton`
subclass and must also fail before `init`.

`volume-popup` supplies the guest subclass for the same archive. Its
initializer decodes `NSCell`, checks the cell owner and empty menu, and
checks them again at `awakeFromNib` alongside the Select volume tooltip.
`popup-delegate` connects a weak protocol-typed delegate before awakening.
The adjacent standard popup starts on Any and Write respectively. Both
guests select Read and quit. These are guest method calls, not pointer
tracking or a launch of Sloth.

The test defines its own delegate and updater. The capture client replaces
`-[NSMenu submenuAction:]` and `-[NSApplication orderFrontStandardAboutPanel:]`
and checks both sender and receiver on dispatch. A second client contains
neither selector spelling. It loads the same nib, checks the live target
methods before launch notifications, dispatches app-owned actions, and quits.
In separate activations it invokes About and the submenu through their menu
items; each exits 127 at dispatch, not during loading. No submenu tracking,
About window, Sparkle update, or launch of the signed binary is claimed here.
