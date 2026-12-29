# Compatibility personalities

## Original Windows PE32 compiler continuation

The [cross-OS continuation](plans/2026-10-25-original-cross-os-execution.md)
adds a distinct hardware compatibility-mode CPU context and a separate PE32
profile over native owned address spaces. The original upstream Windows
`fasmg.exe` now executes its own instructions, prints help, reads source files
and produces exact macro/arithmetic output in Space. The first expanded run has
65 original activations including real compiler error exits and 21 ownership
cycles. Nineteen checked KERNEL32 imports, an explicit empty environment and a
bounded private heap/file profile are supported. The existing PE32+ profiles
remain separate. This is a private kernel-linked integration path; normal
installed-app launch, broader dependencies and Windows GUI apps remain open.

The original upstream macOS x86_64 `fasmg` also executes its own code and
produces the same exact source-derived output through a separate classic
UNIXTHREAD/indirect-symbol profile. The initial expanded run passes65 original
activations,42 actual compiler-error exits and21 lifetime cycles. A high
supervisor window allows its complete original low-address image. Thirteen
bounded libSystem imports translate into native file/clock/VM services after
CPU suspension. This does not execute Apple's dyld/libSystem or provide GUI
frameworks. Normal installed-app/desktop launch remains open.

The original Linux x86_64 assembler also runs unchanged with larger bounded
BSS support. Its65-entry suite includes exact generated macro bytes,42 actual
compiler errors,21 ownership cycles and an original `%t` output checked against
the actual native RTC. Linux `time(2)` requires the timer grant; image limits
are8192 total pages,6144 image pages and24 MiB per segment, with the existing
64-KiB minimum and reserved low supervisor addresses.

The [broader CLI continuation](plans/2026-10-25-broader-original-apps.md)
also runs unmodified-source static QuickJS2024-01-13 and GNU sed4.9. QuickJS
language, BigInt, Unicode/regex, promises, files and real clocks pass; GNU sed
regex/hold-space/file transformations pass. Owned launch vectors accept up to16
strings. Finite zero-descriptor select/pselect6 waits retain the real CPU/VM,
wait for an actual native IRQ and resume after a counter deadline. The optional
retained-terminal edge additionally supports exactly stdin in one readable
fd-set word, with actual queue readiness, indefinite input waits or finite
counter deadlines. Other descriptors and temporary signal masks still refuse.
Timer services require explicit native authority. These are private kernel-linked
integrations, not broader dynamic loading or foreign graphical frameworks.

The [browser prerequisite continuation](plans/2026-10-26-original-browsers.md)
adds direct self-relocating ET_DYN entry at a checked4MiB bias. Actual mapped
entry/program-header addresses feed the existing owned stack and exec builder;
the original foreign runtime performs its own relocation. PT_INTERP, DT_NEEDED,
malformed dynamic metadata and unsupported alignment still refuse before VM
allocation. Original Debian glibc's runtime linker runs help/version/error
scenarios; this does not implement ELF interpreter/dependency loading. Finite
writev supports at most64 vectors and65536 total bytes for synchronous serial or
regular files, with full pointer preflight and exact partial-byte returns. Pipes
and retained-terminal vectors refuse until they have an owned continuation.
Original Helium and Firefox remain blocked before execution.

Original QuickJS also runs its unchanged REPL through actual PS2 input and the
existing protected SCI terminal view. Two processes evaluate code, edit a line,
save and reopen exact file bytes. The optional Linux output profile implements
OPOST|ONLCR with atomic CRLF pairs and logical input-byte return counts; native
queues remain raw and the existing raw launch default is unchanged. Finite
ASCII80x24 ANSI16 pixels are checked independently. This is an interactive
terminal application, not an AppKit/Win32/browser implementation.

The later [original vi checkpoint](linux-vi-workload.md) adds finite protected
Linux syscall7 regular-file readiness and syscall77 inline-file resize. Its EX
edit/save/reopen profile executes original vi; focused interactive TUI support
remains open. Native providers own readiness, bytes and identity, with Linux
structures/errors at the edge. They remain private kernel-linked prototypes.

Space provides bounded foreign ABI fixtures and translator microservices.
The compatibility surface maps onto Space VFS, process, and serial primitives;
it does not provide a general Linux, macOS, or Windows process environment.

**Progress + milestones:** [`personalities-roadmap.md`](personalities-roadmap.md)
Verify: `bash scripts/check-personalities.sh`.

For original iPhone binaries, see [ARMv6 app coverage](#armv6-iphone-app-coverage).
An import bound by the loader, a function called by a test client, and a visible
result produced by the original app are three different observations.

## Running a linked macOS console executable

Boot with `bash scripts/boot.sh --no-gui --no-disk --darwin fixtures/darwin-cli/ppt.macho`.
At the Space prompt, `darwinrun ppt A B` prints the paper tape and returns to
the shell. `--darwin` also accepts a `.app` directory. The boot command and
foreign-syscall tests build the same user libraries. Only the libraries the
loader selects are mapped. `darwinrun` runs the **one executable selected
at packaging**; `ppt` is `argv[0]`, not an application lookup.
For a bundle the packager reads `CFBundleExecutable` from the Mac or iPhone
`Info.plist`; it packages the executable, its guest path, and, for a Mac
bundle declaring `NSMainNibFile`, that one compiled nib file. To include
another file, pass `--bundle-resource` with its path relative to the Mac
bundle's `Contents/Resources` or the flat iPhone bundle root. The packager
also follows one direct `@rpath/` dependency under `@executable_path/../Frameworks`
or `@loader_path/../Frameworks`. These resolve to the same directory only because
the main executable owns the run path. Multiple executable run paths are
ambiguous. A bundled library may carry multiple well-formed `LC_RPATH`
commands, but Space never searches them. Its dependencies must resolve to
known system providers by absolute install name.
To include that framework's own manifest, pass `--framework-info` to
`pack-sci-image.py`. The guest cannot read it from the signed executable alone.
The packager does not scan siblings or search host libraries. These boot
records are neither SCI modules nor kernel exports.

For [Sloth 2.9](https://github.com/sveinbjornt/Sloth/releases/tag/2.9), the
second spelling selects the 454,720-byte Sparkle framework. The release passes
`--verify-developer-id` on macOS. In QEMU the verified Sparkle image passes
inspection, including its two run paths and a 16-byte jump table in `__text`.
Sparkle binds `_CFBundleCopyInfoDictionaryInDirectory`, `_NSClassFromString`,
`_NSFileModificationDate`, `_NSZeroRect`, AppKit's `NSBox` and Foundation's
`NSOperationQueue`, then `NSViewController`. With plain Foundation, binding
stops at `NSXMLDocument`. With XML Foundation, XML2, guest libunwind and
QEMU `Nehalem,+rdrand`, Sparkle binds `_asl_new`, `_asl_open`, `_asl_send`
and `_asl_set`. It also binds `_dispatch_queue_create` and `_dispatch_sync`.
It binds `_dlsym`, `_isatty`, `_mkdtemp`, `_rewind` and `_sscanf` next.
The [stdio client](../fixtures/darwin-stdio/stdio.c) checks `%d.%d.%d`, signs,
whitespace, `%%`, partial assignment and input exhaustion. Other conversions
stop with `EINVAL`. With the current guest libxar, the loader accepts all 293
framework import records and completes Sparkle's 5,564 pointer rebases.
Framework rebase streams allow 8,192 actions. Executable rebases and all
bind streams retain the 4,096 limit. Sparkle now resolves its legacy log
calls and leaves the optional `NSURLSession` and `NSURLSessionConfiguration`
class references nil. The framework finishes binding. Sloth resolves
`_CopyProcessName`, `_LSCopyApplicationURLsForURL`, `_LSCopyKindStringForURL`,
`_MDItemCopyAttributes`, `_MDItemCreateWithURL` and `_NSFileTypeForHFSTypeCode`.
Foundation supplies `_NSHomeDirectory`. AppKit supplies both legacy pasteboard
type names and all six `NSImageName` constants imported by Sloth. The
[SDK client](../fixtures/darwin-text-keys/) checks them as immutable NSString
dictionary keys. These names provide neither clipboard access nor system image
artwork. CoreFoundation supplies `_NSURLVolumeNameKey`. AppKit also supplies
the workspace mount, rename and unmount notification names. With AppKit
selected, Sloth resolves Foundation's `NSAttributedString` and `NSHost`
class references at `0x100029510` and `0x1000294a8`. CoreFoundation supplies
`NSMutableString` at `0x100029520`. AppKit resolves `NSOpenPanel` at
`0x100029500` and `NSPasteboard` at `0x100029588`. The `NSPopUpButton`
superclass and metaclass bind at `0x100029908` and `0x100029930`. Foundation
imports `NSRegularExpression` (`0x100029498`), `NSScanner` (`0x100029538`)
and `NSSortDescriptor` (`0x100029598`) resolve through the selected AppKit
image. Sloth's checked `%s` formatting call at `0x10000a5a1` now binds to
libSystem, as do `_chdir`, `_fcntl`, `_getcwd` and `_getfsstat$INODE64`.
The identity, service and process imports bind too. With the optimized
Objective-C setters, QEMU executes the original entry at `0x10000ac1e`
and follows the jump through `0x100015da2` into `NSApplicationMain`.
AppKit reads past the UTF-8 copyright string and maps the 65,697-byte
`MainMenu.nib`. QEMU now passes the startup reader's 1,536-row check
with Sloth's 1,299 keyed rows and reaches class and string validation.
The reader accepts row 29's Return key equivalent only on a button cell.
Row 39 describes `NSButtonImageSource`. Eight cells share its `NSSwitch`
source, but only Directories and Regular Files start checked. The reader
recognizes that profile and the `NSMutableData` and `NSColorSpace` records
for the search field's gray colors. The host reader accepted all four gray
payloads with Sloth's 4,456-byte ICC profile in a supported graph. QEMU
checked a synthetic equivalent. The reader checks the profile header and
tag-table bounds without applying color conversion.

The reader distinguishes `NSVisibleWindows` from string-only drag types.
It records startup visibility on owned window templates and rejects duplicate
or non-window members. Sloth requests window 6. Detached lookup refuses
startup-visible windows. Connected startup can instead project one such
window with up to 32 ordered children. The original archive passes object validation,
window delegate connector 292, initial focus connector 293 and search
field 61's delegate and `searchMenuTemplate` connectors (600 and 601).
The reader also accepts the custom popup delegate (610), header menu (614),
outline data source, delegate and menu (616–619), and the menu action that
clicks the disclosure button (765). The original archive passes all 26 help
connectors, popup binding 838 and menu binding 845. In QEMU a separate SDK
probe read the unmodified 65,697-byte `MainMenu.nib` and produced the full
startup plan: 199 objects and 130 outlet/action links.

With the guest `lsof` grant and original icon, the unmodified x86-64 release
now opens its main window. The `sloth-main` mode of
[check-modal.py](../fixtures/darwin-dialog/check-modal.py) pins Sloth and
Sparkle and checks initial search focus and the completed refresh count.
Checking Devices shows `Sloth (2)`. Expand all reveals two `/dev/null`
handles from the guest helper. Right-clicking the selected first child opens
the outline's archived menu. Sloth supplies `Kill Process "Sloth" (1)` and
Return opens its Open With submenu with one disabled `<None>` row. Escape
restores the selection. Down and Up then move it between devices.
Sloth disables Show in Finder for the device
and disables Get Info after a click on empty space clears the selection.
Selecting Read with Down and Return hides
both rows and changes the count from two to zero. Control-Q asks AppKit to
terminate through its delegate policy. Both launches exit 0, clear the window
and return to the shell. Relaunch starts at Any with the filters unchecked.
This image omits `Defaults.plist`, the sort label reads `(null)` and some
labels clip. The separate `sloth-picker` run below exposes the executable
as a readable file and reaches `NSOpenPanel` from Sloth itself.

The search field retains a top-level `NSMenu` as its template. The SDK
guest checks menu identity, clears the outlet, installs a temporary menu
and verifies that replacing it releases the last strong reference. Duplicate
outlets, non-menu targets and submenus fail preflight. This covers ownership
only. Space does not yet present the search field's contextual menu.

`NSSearchField` holds its delegate weakly. The startup binder checks the
`controlTextDidChange:` method signature before initialization. Like
[Sloth's controller](https://github.com/sveinbjornt/Sloth/blob/4b8d2d1596e5e5f293fcb51b64c2179e760565c3/source/SlothController.m#L662),
the delegate need not declare protocol conformance. This exception applies
only to the search delegate. Edits and nonempty pointer clears post
`NSControlTextDidChangeNotification` through the guest's default center
with the field as sender. Programmatic assignments stay silent. The SDK
guest checks one callback per typed edit even in whole-string action mode,
after clearing and restoring the delegate. There is no field editor in
`userInfo`, and this does not run Sloth's delayed filtering timer.

`NSWindow.initialFirstResponder` can select an enabled search field in the
window's own content view. The view owns the field. The window records the
selection without retaining it and uses it only after acquiring the modal
input loan. Tab changes live focus without changing this initial selection.
The [connected SDK guest](../fixtures/darwin-application-main/connected.m)
checks clearing and restoring the outlet. On two launches, QEMU types `a`
before any Tab or click, follows focus to Quit, and checks that the guest
reads `needlea` at termination. The separate SDK dialog without an initial
selection still waits for Tab. Neither test implements a general responder chain.

Window and menu delegates use independent weak references. The connected
SDK guest reads the window delegate in `awakeFromNib`, clears it without
changing the application or menu delegate, and replaces it with a temporary
object. When the guest releases that object, `window.delegate` returns nil.
Duplicate connections and targets without `NSWindowDelegate` conformance
fail before initialization. Installing the outlet does not send window events.

Sloth's [disclosure button](https://github.com/sveinbjornt/Sloth/blob/4b8d2d1596e5e5f293fcb51b64c2179e760565c3/resources/MainMenu.xib#L925-L936)
uses a 13×13 triangle and a Boolean `values.disclosure` binding. In QEMU the
connected SDK guest seeds false over the archived on state. A menu item
sends `performClick:` to the button, which updates the preference before
calling the guest delegate with the button as sender. A direct click then
restores the original state. In separate modal runs, Space expands
the focused triangle on Spacebar and collapses it on pointer release. The
guest checks the sender, button, cell and updated preference inside both
callbacks, then quits and relaunches. The app owns outline expansion. The
test exercises the control without claiming to render Sloth's process tree.

Sloth's [lock button](https://github.com/sveinbjornt/Sloth/blob/4b8d2d1596e5e5f293fcb51b64c2179e760565c3/resources/MainMenu.xib#L713-L723)
is momentary. The connected SDK guest restores its initial on state, draws
a Space glyph for `NSLockLockedTemplate` and dispatches the original button
as sender. A click does not toggle the cell or grant authorization. Sloth's
own replacement images and authentication flow are separate and unverified.
The reader also accepts text cells without `NSCharacterPickerEnabled` (cell
119) and still requires a Boolean when the field is present.

The startup reader recognizes the cancel button's accessibility description
dictionary (class row 88) and the search cell and field (rows 90–91).
AppKit and the detached dialog probe build windows from the same validated
ownership and subview order. Removing a view from `NSSubviews` but leaving
it in the ownership table now fails both paths. The detached probe still
binds only application actions and keeps delegate targets unresolved.
A separate SDK launch in QEMU restored the text and placeholder and sent
the field's action to the delegate. The reader accepts `NSBox` separators
(class row 107) with empty subviews and a shared title cell. AppKit draws
each rule along the long axis of its frame and skips it during Tab traversal.
The startup plan distinguishes the empty `VolumesPopUpButton` from the
access-mode popup. AppKit builds standard `NSPopUpButton` instances with
their own cells and ordered menus. In the connected SDK guest, `awakeFromNib`
observed Write selected at index 3. Dispatching Read changed the selection
and sent the popup to the delegate. A disabled separator sent nothing.
The `popup-startup` SDK gate uses the focused work seat. Escape restores
focus without dispatch; Space reopens the menu. Keyboard and pointer selection
each deliver one action across two launches. Tracking temporarily replaces
the parent surface and releases the menu seat before calling the target.
Automatic menus check actions and call `validateMenuItem:` when available.
Nil targets use the same application then delegate lookup as `sendAction:`.
Only the startup loop requests secondary button events. A press in the outline
body tracks its menu with `clickedRow` scoped to the interaction, without
changing the selection. The compact strike renders curly double quotes as
straight quotes. The single work surface clears between menu levels, so the
parent is not visible behind the menu.
Sloth's validator calls its own `NSWorkspace` category. Libobjc searches the
executable's bounded `__objc_catlist` in reverse order before framework and
base methods, without modifying provider classes. This covers method lookup,
not executable category protocol adoption, property enumeration or `+load`.
Sloth's access-mode popup also has a `menu` outlet to a separate submenu.
The guest setter replaces the cell's initial menu before `awakeFromNib`,
preserving the submenu's original parent and actions. A separate SDK launch
binds the popup cell's `selectedValue` to `values.accessMode`. Reading the
selection matches a stored title against the current menu. With no default,
the archived selection survives without writing it back. Dispatch through
the cell stores the chosen title before calling the delegate. This does not
install an observer or intercept actions owned by a replacement submenu.
The x86-64 release declares its `VolumesPopUpButton` delegate at offset 8.
Space's `NSPopUpButton` occupies 184 bytes. For main-image Objective-C
subclasses, libobjc now grows the layout superclass-first and moves writable
`__objc_ivar` offsets before allocation or reflection. It accepts ordered,
nonoverlapping fields aligned up to eight bytes. The SDK guest checks two
generations of synthesized accessors against live popup selection and cell
ownership. A popup creates its default menu with `+[NSMenu new]` once.
`-init` already initializes the empty title and item storage. Explicitly
assigning `nil` keeps the menu detached on subsequent reads.

For a popup class swapper, AppKit checks the main-image subclass and
initializer ABI, unmaps the archive and calls the guest's `initWithCoder:`.
The private keyed decoder exposes `NSCell` during that call. The superclass
attaches the cell, menu and selection to the original receiver. The SDK
guest verifies their identities through `awakeFromNib` and receives its
weak, protocol-typed delegate through the setter. This does not exercise
Sloth's volume discovery or workspace notifications.

The [startup profile](../fixtures/darwin-nib-plan/) fits 208 objects and
192 links. Sloth has 203 children plus the owner and 163 connectors,
including 25 bindings and 26 help connectors. The SDK probe exercises the
capacity with ordinary outlets, not those binding and help semantics.

Sloth's scroll view 182 owns header 189, but the header's visual parent is
clip 190, which has no independent editor identity. The reader checks that
layout, both scroller targets and the reciprocal header and outline references
in a synthetic empty-outline archive. The SDK probe also reads a single
column's identifier and title. The column owns its data cell, whose control
is the outline. AppKit builds the five visual children in archived order,
including the private header clip and corner. The two clips own the outline
and header. Their parent links resolve the reciprocal table and header
queries without retaining siblings. This does not yet route wheel events.

Sloth's outline stores an `NSNib` under the `children` column identifier.
The reader accepted the original 8,765-byte cell archive (row 222) in
isolation. The SDK guest checks the same structure inside a synthetic
startup archive. Neither the two outlets nor the two `objectValue` bindings
become startup connections. The scroll view's optional single-touch pan
recognizer must target its own scroll view with `_panWithGestureRecognizer:`.
This check installs no input handler. Only a validated template enables
the `objectValue.displayname` text projection. AppKit indents printable
ASCII labels by node depth without instantiating the cell or drawing icons.

Sloth 2.9's [window source](https://github.com/sveinbjornt/Sloth/blob/2.9/resources/MainMenu.xib)
identifies view 274 as a spinner hidden when stopped. The connected SDK
guest receives the actual subview through a typed setter and checks its
initial spinning style, frame and subview order. Space does not animate it
or write Sloth's direct `progressIndicator` ivar.

The SDK reader projects the tree controller's `children` key and the
`treeController` and `content` outlets in both directions. Its private
`_NSManagedProxy` has no editor identity. The reader checks that tree 586
gets both `self.sortDescriptors` (849) and `content` (853) from controller
288 and that outline 186 gets `arrangedObjects` (889) from that tree.
It matches the three outlets by endpoint and name, independent of UID order.
The connected SDK guest receives the tree through a typed outlet. Its
`content` and `sortDescriptors` getters supply the arrays when the guest
reads the controller. Replacing either array updates the arrangement on the
next read. This is a one-way binding, without KVO or writeback. A Boolean
getter in place of an array getter fails before the guest's `init`.

The bound outline enumerates the arranged nodes in depth-first order.
Expansion belongs to the current arrangement. Replacing content or sorting
rebuilds it, so old nodes no longer have row numbers. The SDK guest expands
and collapses a three-level tree recursively, reopens its parent alone and
checks sorted and restored row order. It also changes the column title via
the shared `NSTableHeaderCell` and verifies dictionary snapshots survive
edits to a mutable copy. A single archived `NSTableColumn` supplies the title,
identifier, width limits and ascending sort prototype. The outline owns
the column array and clears the column's table reference on release.

AppKit checks both setter spellings before considering a guest ivar without
a property. A temporary spelling can probe method metadata but cannot be
sent as a selector. The first matching ivar must declare a compatible object
type. AppKit queries `+accessInstanceVariablesDirectly` outside the archive
mapping before initialization and again before connecting objects. The SDK
guest reads its `NSMenu` back in `awakeFromNib`; a policy veto or an
`NSWindow` declaration stops startup before delegate initialization.

In QEMU the unmodified Sloth executable passes the class checks for all
199 objects and the direct `accessModeSubmenu` type check at connector 528.
Table header 189 accepts menu 392 at connector 614. The header and outline
retain independent menus. The SDK guest replaces and clears both, checking
the last release through a weak reference. This does not draw a context menu.
Outline 186 accepts controller 288 as both `dataSource` and `delegate`.
Each connection checks its own protocol and uses an independent weak slot.
Replacing one and releasing its target clears only that slot in the SDK
guest. Bound rows still come from the tree, not data-source callbacks.
Sloth passes preflight for all 130 links. The window loan grants no
authority over other applications, so AppKit leaves Hide Others and Show
All disabled with neither a target nor an action. This applies only to
menu commands addressed to the application owner. The SDK guest checks
both commands, normal Preferences delivery and refusal of a misdirected
connector. In QEMU Sloth returns from its own mounted-filesystem scan with
a 128-record `statfs` buffer, enumerates the volume dictionary and returns
from `VolumesPopUpButton` setup. With `--display-info --focused-work-surface`,
AppKit constructs its 892 × 611 window and 27 direct children. Sloth then
enters its embedded Sparkle framework, which sends `isEqualTo:` to compare
bundles. Foundation forwards the comparison to `isEqual:`. Canonical bundles
compare by identity; the [SDK probe](../fixtures/darwin-main-bundle/) also
checks a guest override, distinct instances and nil.

Sloth 2.9 reaches `applicationDidFinishLaunching:`. Without the optional guest helper, at `0x10000ade2` it
takes the missing `/usr/sbin/lsof` branch. The original binary presents
“System corrupt / No binary at path /usr/sbin/lsof”. The [QEMU check](../fixtures/darwin-dialog/check-modal.py)
pins Sloth and Sparkle, checks the rendered message, clicks OK, relaunches
and presses Return. Sloth terminates with status 0 both times. This shows
its diagnostic, not the process browser. With the separately packaged
`--darwin-lsof` helper, QEMU takes the branch to `0x10000ae3f`, sets the
represented URL, hides the unavailable authentication control and connects
the volumes submenu. Sloth clears every access-mode menu row, including
the separator. Clearing a separator keeps it disabled and unchecked;
nonzero separator states and writes to bound states remain unsupported.
Sloth now formats CoreTypes paths and populates the filter menu. A nil
tooltip on a separator misses the icon dictionary without permitting nil
keys in writes. `NSWorkspace iconForFileType:` produces independent 16×16
guest TIFF images for quoted `thom`, `lock` and `ulck` codes and a generic
document otherwise. It does not read host icons or grant file access.
The [panel client](../fixtures/darwin-open-panel/client.m) samples the alpha
channel and checks size and template isolation without a selected app icon.
Two focused launches finished the twelve defaults registrations, configured
the outline, updated the disclosure button and entered `refresh:`. Sloth
clears selection, disables controls, sets the outline alpha to 0.5 and
centers the progress indicator. Both launches started the spinner and
requested a high-priority global queue (priority 2) at `0x10000b985`.
With the helper grant, both runs retained the queue, submitted the refresh
at `0x10000b9cc` and reached `+[FSUtils mountedFileSystems]` on the worker.
Its `0x43c98`-byte frame now fits. Both launches passed `getfsstat`, parsed
helper output with `substringFromIndex:` and converted the PID with `intValue`.
Both runs resolved the current guest PID at `0x100003c13` and read its
bundle URL and path. Both workers obtained `+[NSWorkspace sharedWorkspace]`
at `0x10000dbb5`. With `Contents/Resources/AppIcon.icns` selected, the
worker's `iconForFile:` send at `0x10000dbf9` returned through Foundation
and CoreFoundation. Both launches passed `typeOfFile:error:`,
`type:conformsToType:`, `bundleWithPath:` and `bundleIdentifier`, then
`GetProcessForPID`. Both workers formatted the process serial number with
`+[NSString stringWithFormat:@"%d", …]` at `0x100003f31`. In two traced
launches `setUnfilteredContent:` returned from its atomic setter, Sloth's
`setTotalFileCount:` stored 2 at `0x1000132a8`, and the worker queued its
main-thread completion and drained its pool. The initial paint can race
that worker. The startup loop now runs the completion, stops the spinner
and repaints the filtered tree. The guest supplies the rows and counts.
Without the helper grant, launch exits 127 before reaching this lookup.

The [panel client](../fixtures/darwin-open-panel/client.m) on main
loaded Sloth's original 201,555-byte icon as its selected `First.icns`.
QEMU showed the `ic11` image in the popup, with all 256 pixels checked
against the composited 32×32 PNG on both normal and focused rows. This
tests the resource path separately from Sloth's process list.

The [string SDK client](../fixtures/darwin-string-split/split.m) checks UTF-16
suffix offsets across supplementary scalars and embedded NULs. Past-end and
split-surrogate offsets terminate the guest rather than returning invalid UTF-8.
`intValue` accepts an ASCII decimal prefix with optional whitespace and sign,
returns zero without digits and clamps to signed 32-bit bounds.

The [connected SDK client](../fixtures/darwin-application-main/connected.m)
checks that an outline stores and clears its double action and keeps local
and external drag masks separate. These are table settings only. They do
not dispatch double clicks or grant drag access. Button `intValue` shares
the two-state cell and its existing defaults binding. No authorization
function or process list is supplied.

The outline supports a single visible selection via `selectRow:byExtendingSelection:`
with extension off. The arrangement root borrows the selected node, so replacing
the tree cannot transfer selection to an unrelated row. Collapsing an ancestor
clears the hidden selection. The SDK client checks both deselection methods,
replacement, collapse and rebuild. The focused startup window uses the same
body rectangle and complete 22-pixel rows for drawing and hit testing. A
pointer press focuses the outline. Up and Down stay within visible rows.
User selection changes post `NSOutlineViewSelectionDidChangeNotification`
with the outline as sender to the guest notification center. Table alpha
is stored and readable. Disabled controls skip focus traversal, Return,
pointer activation and `performClick:`. The [modal guest](../fixtures/darwin-dialog/)
checks that restoring the control also restores its action.

The linked main stack grows down from `0x60010000` to `0x5ff90000`
(512 KiB, user RW/NX). The loader clears it on entry and return without
moving argv or the private heap. A bound worker gets a separate 512 KiB
RW/NX stack at `[0x60f90000, 0x61010000)`, cleared on teardown. Its top
and the adjacent queue page have not moved. Libobjc accepts worker stack
storage only from that stack; main's checks still cover the upper 64 KiB.
The [worker probe](../fixtures/darwin-dispatch-worker/) preserves 80 page
markers and distinct errno slots across a switch in a 320 KiB frame.
The [SDK volume probe](../fixtures/darwin-statfs/)
checks short and full writes and an untouched final record on the stack.

Sloth's 15 menu control connectors without `NSDestination` request responder
dispatch. The reader preserves a nil target for these menu actions. Explicit
null UIDs, missing outlet destinations and missing button targets fail validation.
The connected SDK guest performs Preferences with the delegate installed,
removed and restored. AppKit looks up the action on the application and then
its current delegate at the time of the click. For nil targets only, AppKit
can supply stable names for standard window, printing and editing commands
absent from the executable. This does not install handlers. The SDK guest
checks that `arrangeInFront:` returns NO without a responder and delivers
nothing. The same command explicitly targeting the application fails before
initialization. Dispatch does not yet walk a key window's view hierarchy.

AppKit restores `toolTip` strings for menu items, buttons, standard popups
and search fields before `awakeFromNib`. The SDK guest replaces and clears
tips independently of neighboring controls, menu items and the search menu.
The reader preserves both the custom popup's class and its tooltip in either
UID order. That check does not instantiate the subclass. Space does not
display hover bubbles.

AppKit resolves one root-owned `NSUserDefaultsController` with
`NSSharedInstance = true` (Sloth object 839) through the same provider check
as `sharedUserDefaultsController`. The connected SDK guest checks identity
through a typed outlet and writes through both `values` and the standard
defaults store. A false flag or duplicate controller fails before delegate
initialization.

Eight of Sloth's 20 defaults bindings use the same switch pattern as
connector 907, `value: values.showApplicationsOnly`. For these version 2
connectors, AppKit copies the key before unmapping the archive. The button,
cell and painter read the current Boolean when asked. A click writes the
new value before target/action dispatch, even when there is no action.
The SDK guest starts with an unchecked archive and a true preference, changes
it through both defaults interfaces, then calls `performClick:` and checks
the stored result and an unrelated key. It rejects duplicate bindings,
nested paths, inconsistent labels, wrong destinations and push buttons.

Eight matching menu items share those preferences. The SDK guest pairs
connector 907 with the shape of 845 and checks that the checkbox and menu
item see each other's writes. `performActionForItemAtIndex:` toggles the
preference even without a selector. Disabled items do nothing. The reader
rejects separator bindings and unexpected modifier masks. The guest reads
Command-7, Command-Option and Command-Shift as metadata. This does not
register shortcuts or draw a menu. Unbound menu items restore archived
checkmarks and accept off, on and mixed states. Popup selection moves the
checkmark from Write to Read in the guest. Bound items still read the live
preference and do not redraw automatically when defaults change.

Sloth's two search options (connectors 859 and 869) use a one-entry
`NSDictionary` with `NSConditionallySetsEnabled = false`. The SDK guest
checks that changing the Case Sensitive preference updates the checkmark
state without overriding manual enablement. True, integer zero, other keys
and extra values fail before initialization. The popup binding accepts no
options.

The reader recognizes all 49 class descriptors in Sloth's 1,299-row archive
and now accepts its five UTF-16BE menu item titles and shared Backspace
key equivalent. Before initialization it checks surrogate pairs, control
characters and the 255-byte UTF-8 limit. The [SDK guest](../fixtures/darwin-application-main/connected.m)
reads back `東京`, `Check for Updates…`, `Space 🚀` and Backspace after
AppKit copies the strings. This tests string ownership, not glyph drawing.

Sloth stores a second `NSTableCellView` (UID 621) under table column 198.
The reader validates both copies, including the outer image and text outlets
(620 and 646) and value bindings (898 and 866). Only the embedded template
has a reuse identifier. A focused reader check on the original archive
removed five editor objects from 204 owned identities after validating their
ownership and editor IDs. The [SDK probe](../fixtures/darwin-nib-plan/README.md)
checks the resulting live plan in QEMU. Neither check instantiates table rows.

The reader accepts Sloth's buffered window template (UID 6) and content
view (UID 12). A window identifier can be nil or a string UID. The reader
checks the optional autosave name, style mask 15, transparent title bar,
tabbing mode 2 and layer-host flag as archive metadata. Space does not
persist the frame, draw title-bar effects or group windows into tabs.
The [SDK progress guest](../fixtures/darwin-application-main/connected.m)
uses `contentView.bounds` to center a 32×32 indicator at (374, 164) in a
780×360 view, then verifies that the indicator's local origin stays zero.
Four flexible margins recenter it at (384, 184) when the content grows to
800×400. A width-only spring instead grows it by 20 pixels. Invalid geometry
leaves the entire frame unchanged. This resizing applies to direct progress
children, not arbitrary constraint hierarchies.

The reader accepts the empty subviews and named image on Sloth's Refresh
button (UIDs 14 and 19). The SDK guest reads the title and Return key and
dispatches the button to its own delegate. The plan retains the resource
name, not pixels. Sloth's RGB text color and the outline's explicit `$null`
data source and delegate are metadata, not live callbacks. The search
context menu's `NSNoAutoenable` setting controls manual enablement before
`awakeFromNib`, independently of other menus.

Connector 658 (`arrangeInFront:`) has no `NSDestination`. Showing the
window does not establish full first-responder routing for nil targets.

The [process client](../fixtures/darwin-self-process/self-process.c) launches
under an alias. `proc_name` and `proc_pidpath` read the packaged image name
and path, while `sysctl` returns the original argv separately. `KERN_PROC_PID`
reports only this activation's PID, command and guest UID in the macOS 10.12
x86_64 layout. Other fields are zero. `kill(pid, 0)` checks this PID and
`kill(pid, SIGKILL)` ends only this activation with status 137. The QEMU
test rejects a foreign PID and launches the app again with different arguments.
There is no host process enumeration, group signaling or general signal delivery.

The [lookup client](../fixtures/darwin-lookup/lookup.c) checks the synthetic
owner of guest files: UID and GID 0 both name `guest`, with home `/Users/guest`.
Unknown IDs have no account record. The BSD name helpers can return unsigned
decimal labels instead. These IDs confer no Space or host authority.
Sloth supplies a network-order port at `0x100003b13` and reads one back at
`0x100003bbf`. The guest matches exact service names and protocols for SSH,
SMTP, DNS (`domain`), HTTP, NTP, HTTPS and mDNS. Unknown combinations return
NULL. This is a local label table, not a socket or name-resolution service.

Sloth counts mounts at `0x10000446c` and requests the records at `0x10000448e`.
The [volume client](../fixtures/darwin-statfs/statfs.c) exercises both calls
in QEMU. The guest sees a sealed `/` and two writable roots, `/tmp` and
`/Users/guest`, sharing a single quota. A short buffer receives only whole
records. The query never enumerates the host's mounts.

Sloth requests mounted URLs at `0x100004f62`. `NSFileManager` reads those
same guest records through `getfsstat`, skips non-browsable mounts when
requested and constructs directory URLs through CoreFoundation. Resource
keys are prefetch hints. File-reference URLs remain unsupported. The
[file manager client](../fixtures/darwin-file-manager/) verifies all three
paths after draining its autorelease pool. No mount lookup grants file access.

The [sort descriptor client](../fixtures/darwin-sort-descriptor/client.m)
compares dictionary values by key and calls a guest-defined selector. It
also reverses a captured comparator and uses it after releasing the original
descriptor and draining its autorelease pool. Keys can be nil, `self` or a
direct dictionary key. General key paths and localized string ordering remain
unsupported. A descriptor alone does not sort a table view.

The same SDK guest builds an `NSTreeController` with a direct dictionary
key for children. `arrangedObjects` returns a root whose `NSTreeNode`
children retain the original models. Each sibling list sorts independently
using the guest's descriptors, leaving the source arrays unchanged. Replacing
content, the children key or descriptors refreshes an existing arrangement.
For in-place changes the caller must send `rearrangeObjects`. The guest
checks that clearing the sort restores input order and a retained leaf keeps
its model but loses its parent after teardown. The provider accepts up to
32 siblings per array and eight levels below the root, subject to the guest
arena. Invalid child collections stop the guest; the next launch starts fresh.

Sloth uses `firstMatchInString:options:range:` at `0x1000056b5` as a Boolean
test. The [guest client](../fixtures/darwin-regex/client.m) also checks the
whole-match range, mutable pattern snapshots, retained results and malformed
patterns. The [engine tests](../fixtures/darwin-regex/check-engine.c) exercise
the IPv4, IPv6 and digit expressions separately. The matcher supports ASCII,
case folding, grouping, alternation, ranges and greedy repetition. It rejects
unsupported patterns with an error. Unsupported input or exhausted matching
budgets stop the guest rather than reporting a false negative. This is not
ICU: Unicode matching and capture subranges are unavailable.

The [scanner client](../fixtures/darwin-scanner/client.m) exercises `scanInt:`
and `scanHexInt:` on copied ASCII strings. Successful scans clamp overflow;
failed scans leave both cursor and output unchanged. Skipping uses the default
ASCII whitespace set. Neither class requests host services.

The [popup subclass](../fixtures/darwin-popup/client.m) shares a populated
submenu with its parent menu, as Sloth's Access Mode outlet requires.
`setMenu:` retains the menu without moving its items. Replacing it selects
the first item; assigning the same menu preserves the selection. Explicit
`nil` clears the menu. The SDK guest checks title lookup, an `itemArray`
snapshot across removal, and the original parent relationship after the
popup switches menus. Popup subclasses now create and accept replacement
`NSPopUpButtonCell` instances rather than ordinary button cells. Sloth's
`VolumesPopUpButton` uses the selected item's `toolTip` as a volume path.
The SDK guest checks that each item copies its string, preserves the copy
across pool drain and selection changes, and clears it on assignment of nil.
`representedObject` retains the original object independently. The guest
mutates the source string, checks that only the represented value changes,
then removes the item and clears its represented object without losing the tooltip.
It also populates the menu from guest mount URLs, drains the pool, selects
`/Users/guest` by tooltip and checks both the `guest` title and retained URL.
This does not display a hover tooltip or decode a custom class with `initWithCoder:`.

Sloth requests `generalPasteboard` at `0x1000106a9`. Space keeps this board
private to the activation. The [SDK client](../fixtures/darwin-pasteboard/client.m)
declares two types with a nil owner, writes strings and arrays of strings,
then mutates the originals. The board keeps immutable snapshots through a pool
drain. Clearing or redeclaring the board advances its change count. A second
launch starts empty even when the previous guest left data behind. Promised
data, arbitrary property lists and sharing with other apps remain unsupported.

The [panel client](../fixtures/darwin-open-panel/client.m) exercises Sloth's
[Open With menu pattern](https://github.com/sveinbjornt/Sloth/blob/4b8d2d1596e5e5f293fcb51b64c2179e760565c3/source/NSWorkspace%2BAdditions.m#L129-L156).
In `choose` mode it initializes an empty `NSMenu`, sets its title to the
document path, then changes and releases the source string. It checks that
the path exists and excludes `/dev/` before querying `NSWorkspace` for a
default application. `hasPrefix:` and `hasSuffix:` compare literal UTF-16
units without normalization. The selected CoreServices provider finds no
handlers, so `URLForApplicationToOpenURL:` returns nil. A missing provider
or a list without a known default is unsupported. The guest invokes
`performActionForItemAtIndex:`. The `Select...` action reads the original path
from the sender's menu before running the picker. In `choose` mode QEMU
input drives only the picker. `NSWorkspace.isFilePackageAtPath:` and the
picker both check the selected main application directory against the guest
filesystem. The SDK client recognizes the returned bundle, rejects its
`Contents` directory, the document and a nonexistent `.app`, and opens no
document in another process. Other package types are unsupported.

In `popup` mode the same client calls `popUpMenuPositioningItem:atLocation:inView:`
with a screen point and nil item and view. QEMU checks that Escape, a disabled
row and a separator cancel without calling the target. Return and a pointer click on `Select...`
each release the menu's seat before the action opens the picker. Choosing
`Panel.app` delivers `Marker` to the running delegate as in `launch` mode.
The first enabled row starts with focus. Up and Down wrap through enabled
items, skipping separators. Moving over a disabled row or separator clears
the highlight; Up then selects the last enabled item and Down the first.
Clicking `Panel` below the
separator or moving there and pressing Return passes the running bundle's path
from the item's tooltip and the document path from the menu title directly to
`openFile:withApplication:`. The guest delegate reads the marker byte once and
the picker retains no selection. The client supplies this target explicitly;
it does not discover a default application or start another process.

In `submenu` mode the SDK client puts that menu under an Open With item.
Clicking the parent or pressing Return releases its seat before opening the
child at the same point. AppKit calls the child delegate's `menuWillOpen:`
before reading the rows. The guest checks the menu identity and enables
`Select...` there. Escape at either level cancels without invoking an action.
QEMU checks that only opening the child calls its delegate, that accepting
the picker delivers `Marker` once, and that missing display or focus grants
still prevent tracking. The two levels share one seat sequentially. Each
manually enabled menu must fit in the work area with at most 32 rows including
separators. There is no simultaneous cascade, hover opening or view attachment.

The SDK client also checks `NSFileManager.displayNameAtPath:` for Sloth's
menu labels. The method returns `Panel` for the selected application, while
the picker and URL retain `Panel.app`. Other accessible paths use their
literal leaf name. Missing paths return nil. This does not localize names,
register a default handler or authorize `openFile:withApplication:`.

Sloth's [menu delegate](https://github.com/sveinbjornt/Sloth/blob/4b8d2d1596e5e5f293fcb51b64c2179e760565c3/source/SlothController.m#L1322-L1330)
rejects processes, and its workspace category rejects `/dev/` paths. The
`sloth-picker` run adds `--bundle-executable-file` to the same signed-release
image with `--darwin-lsof` and `--bundle-resource AppIcon.icns`. The helper
already reports the running executable. Only the explicit file selection
makes it readable at `/Applications/Sloth.app/Contents/MacOS/Sloth`.

The gate starts `darwinrun --display-info --focused-work-surface Sloth
-showProcessBinaries YES -showRegularFiles YES`. Expand All shows the file.
Sloth replaces its label with an attributed string on selection. The outline
uses the same single-run foreground color as text fields, with the selection
color taking precedence. Right-click, Down, Return, Return follows Open With
→ Select... to the guest's application picker. Escape cancels. Repeating the
sequence and pressing Return selects `Sloth.app`. Both paths restore the
selected row. Control-Q exits 0 and relaunch without arguments restores the
empty filter result. The gate alternates cancellation and acceptance for
eight visits in one launch (and supports `--picker-visits N`, verified through
32 visits in one launch). Previously Sloth exited 127 on the fourth visit, and
later on the thirteenth visit when 272-byte 32-slot `SpaceImmutableArray`
allocations for 0–1 element arrays exhausted the 48 KiB `INS2` object arena.

The startup window owns the two menu windows and the picker's detached
content until its loop exits. AppKit revalidates menu items on each visit,
rebuilds rows when their count or classes change, and clears item and path
references on dismissal. Fixed picker filters and row labels use static
`NSString` literals so cached picker rows pin no CoreFoundation slots; only the
dynamic bundle leaf while the picker is open and the temporary path passed to
`fileURLWithPath:isDirectory:` on Accept use counted CoreFoundation strings,
released on dismissal or URL construction. The workspace checks the
executable's bundle path against the guest filesystem and compares UTF-16 code
units through `NSString`'s `length` and `characterAtIndex:` selectors without
allocating a temporary string or UTF-8 cache. Foundation allocates 0–1 element
immutable `SpaceImmutableArray` instances (such as `@[@"app"]`,
`URLsForDirectory:inDomains:`, and `[panel URLs]`) using a compact 24-byte
`small_array_class` (`32 B` aligned in `INS2`, zero `guest_malloc`) while
keeping the 272-byte inline layout for 2–32 element arrays and the existing
spilled dictionary-snapshot path above 32 elements. Cancel leaves no selection.
The panel keeps the URL array until reuse or deallocation; a caller can retain
its own snapshot.

Dismissal hides the window and detaches its graphics context. The activation
keeps the mapped surface and input ring. Showing the parent drains pending
input and gives it a new focus generation. Surface destruction or process
exit releases the mappings. The Objective-C `INS2` arena still reserves
disposed addresses rather than recycling slots, so successful reuse past 32
visits still does not prove unlimited visits.

Sloth sizes [Open With icons](https://github.com/sveinbjornt/Sloth/blob/4b8d2d1596e5e5f293fcb51b64c2179e760565c3/source/NSWorkspace%2BAdditions.m#L75-L113) before assigning them to menu items.
`NSWorkspace.iconForFile:` accepts the same main application as the picker.
It reads `CFBundleIconFile` from the guest's selected XML manifest and adds
`.icns` if omitted. Only a direct child of `Contents/Resources` selected at
packaging can supply pixels. Naming an icon grants no access: the SDK test
selects only `Second.icns` and gets nil for a manifest naming `First.icns`.
With `First.icns` selected, the client changes its logical size from 16 × 16
to 12.5 × 14 points. The menu item retains the same TIFF after the pool
drains and after self-assignment. It clears the image before invoking Select.
In `popup` mode the direct `Panel` row keeps its 16 × 16 icon after the
pool drains. AppKit blends the decoded pixels over the current row color.
QEMU checks all 256 pixels against the source pattern on normal, highlighted
and pressed rows. This path accepts only non-template images at their native 16 × 16
size. It does not resample pixels or discover installed applications.

The same client checks the
`NSOpenPanel → NSSavePanel → NSPanel → NSWindow` hierarchy and independent
selection options. It also checks the `NSWindow.representedURL` assignment
that follows Sloth's helper check. An empty URL string creates a non-file
URL. Each window copies its URL independently, survives the caller's pool
drain and releases the old value on replacement, clearing or teardown.
This property grants no file access. A file URL gives the window a stable
document button. Clearing the URL releases it. Sloth's empty URL has no
document button. The SDK probe checks that a button cell retains its image
across a pool drain and that a hidden button can be shown again. Hidden
buttons are skipped during painting, hit testing and keyboard traversal.
`applicationIconImage` uses the same selected ICNS file as the workspace;
`imageNamed:` searches the guest catalog and selected ICNS resources. No
system templates, standalone PNG fallback, named-image cache or title-bar icon drawing
are provided.

Like Sloth, the bundled client imports
`kUTTypeApplicationBundle` from CoreServices for the filter, obtains the
local Applications URL by indexing the file manager's result and gives it
to the panel. The rebuild checks the symbol's provider because AppKit also
re-exports it. Both values survive
an autorelease pool drain. These values grant no access to files. With a
fixed modal or focused work loan, `runModal` offers the image's single main `.app` only when its
directory exists in the guest filesystem. The picker accepts no filter, or
a list containing `app` or `com.apple.application-bundle`. It compares these
names literally, without a type-conformance database. With a `txt` filter,
the picker shows no matching applications. On a fixed modal, Tab focuses
the first available button. On a focused work surface the application row
or, without a match, Cancel gets focus automatically. Return activates the
focused button. Only an OK response publishes the selection;
`URL` and `URLs[0]` identify the same guest file URL after a pool drain.
The SDK client derives `Panel.app` from the selected URL's path using
`NSString.lastPathComponent`, a selector Sloth uses for menu labels and
process names. Foundation strips trailing slashes, preserves the root slash
and returns an owned UTF-8 slice with a UTF-16 length. This string operation
neither looks up the file nor grants permission to launch it.
The SDK probe clears an existing `<None>` menu entry before rebuilding
Sloth's Select action. Before selection and after cancellation, `URLs`
returns an empty array and `URL` returns nil. Sending `count` to nil would
also return zero, so the probe checks the array itself. Escape and the Cancel
button return zero even when the bundle has keyboard focus.
The QEMU gate checks both missing and display-only
loans (exit 127), selection, cleared scanout and fresh focus on relaunch.
It also reopens the same panel in one activation. With multiple selection
enabled the only available result is still one guest bundle. After changing
the filter to `txt`, the guest cancels and verifies that the panel cleared
its selection while a retained copy of the previous result remains valid.
The panel [hides its backing](compositor-client-split.md#cpl3-darwin-loans-bounded-pixels-or-a-focused-modal)
between runs. The SDK probe selects by pointer and keyboard on the same
work surface profile as Sloth. Without the helper, Sloth shows its missing-engine
alert before this action. The SDK probe's `launch` mode follows Sloth's
`URLs[0].path` through `openFile:withApplication:` at `0x100006421`.
Escape skips the request and exits 0. Return selects `Panel.app` for the
guest resource `Marker`. `NSWorkspace` can deliver `application:openFile:`
on the main context to the running bundle's own delegate. It checks the
application directory and the selected read-only file before dispatch.
The delegate receives a name and must open it with its existing authority.
The SDK probe checks refusal without a delegate, missing files and other
applications, then reads `S` from `Marker` twice and returns NO then YES.
Both results reach the caller. The picker clears, the process exits 0 and
a fresh process selects again by pointer. Sloth also accepts the picker
selection, but does not provide the SDK probe's document handler. No other
process starts and the test does not establish that Sloth opened a document.
The connected SDK guest opens the panel from a
startup search delegate, verifies the selected `LaunchProbe.app` URL on
Return and a nil URL on Escape after relaunch, then quits from the restored
window. This supports one synchronous panel, not arbitrary nesting, host
application discovery, multi-file results or launching the selection.

Sloth creates mutable strings at `0x100008304` and `0x100009061`. The
[SDK client](../fixtures/darwin-mutable-string/client.m) builds a permission
string using `+string` and `appendString:`. Each append replaces the retained
immutable value, so copies keep their previous contents even on self-append.
This supports UTF-16 indexing and counted UTF-8 bytes, not arbitrary range
edits. `isKindOfClass:` walks the guest runtime's bounded superclass chain.

The `CFS2` provider keeps classes in its first page. Like the set classes,
`NSMutableString` and `NSInputStream` now carry their metaclasses in the
read-only body. The loader follows the class's checked `isa` for those
metaclass imports. Older providers retain their primary stream metaclass
export. The mutable string requires Foundation's `NSString` and libobjc's
deferred-return support. It does not require AppKit.

Sloth's code at `0x100003565` and `0x1000035fa` sends `hostWithAddress:`
then `name`. The [SDK client](../fixtures/darwin-host/client.m) exercises
these calls independently. `NSHost` copies a numeric IPv4 or IPv6 address
and preserves its spelling across pool drain. `name` returns nil because
Space has no reverse resolver here. The provider makes no network requests.

The [Foundation keys client](../fixtures/darwin-foundation-keys/) checks the
quoted strings for Sloth's `thom`, `lock` and `ulck` icon codes. This conversion
accepts four printable ASCII bytes, preserves spaces and case, and returns nil
for other inputs. It does not retrieve icons.

The [metadata client](../fixtures/darwin-mditem/) exercises CSV6 CoreServices
with MDI1 CoreFoundation. Only selected package nodes yield metadata items.
Of those, only the exact main application root has a known content type.
The returned dictionary owns its lifetime independently of the request and
item. It supports CF lookup, not Objective-C messages or Spotlight searches.

The [LaunchServices client](../fixtures/darwin-launch-services/) checks
the CSV5 file-kind calls against selected and omitted bundle resources.
File kinds come from package access checks, not URL directory hints. The
guest returns owned `Document` or `Folder` strings and has no registered
application handlers. This provides neither a host registry nor Spotlight.

The [Process Manager client](../fixtures/darwin-process-info/process-name.c)
checks `GetProcessForPID` and `CopyProcessName` independently. Only the
current activation is visible. Its name is the ASCII executable basename,
not a localized bundle name. A serial number grants no AX access.
Binding the lookup function does not mean Sparkle's optional
CoreFoundation symbols exist.

The [guest probes](../fixtures/darwin-probes/probes.c) call `dlsym` with
`RTLD_DEFAULT` and unprefixed names. The guest can resolve `strlen`, `strcmp`
and eight public CoreFoundation functions for types, ownership, data, string
conversion and dictionary lookup. Packaging CoreFoundation without mapping it
does not expose these functions. Other handles, private names and worker
entry points return NULL. There is no host lookup, `dlopen` or `dlerror`.
Linked serial streams, pipes and files have no terminal discipline: `isatty`
reports `ENOTTY` for live descriptors and `EBADF` for invalid ones. Rebuild
both clients with `bash fixtures/darwin-probes/rebuild.sh SDK OUTPUT` using
the [macOS 10.12 SDK](../fixtures/darwin-cli/README.md#rebuild-and-check).

The [ASL client](../fixtures/darwin-nslog/asl.c) checks the diagnostic path
used by Sparkle. Guest libSystem copies fields into the activation heap and
writes accepted messages to guest stderr. There is no log daemon, persistent
store, remote control or host logging service.

The [legacy log client](../fixtures/darwin-nslog/oslog.m) uses the 10.11
`_os_log_create` and `_os_log_internal` ABI. The guest copies the subsystem
and category and formats a single `%{public}@` through Objective-C. It redacts
`%@` and `%{private}@`, filters debug and info, and rejects unsupported
conversions before writing. This does not implement packed `_os_log_impl`.

For a bundled library, `LC_DATA_IN_CODE` describes inline data, not fixups.
The loader checks that the table occupies a disjoint range of `__LINKEDIT`
and contains whole eight-byte records of known kinds. Their nonempty ranges
must be ordered, disjoint and inside `__text`. The RectProbe regression runs
twice with a literal at the end of `__text`, then rejects an extra byte that
would overlap the first stub. Signed frameworks still require verification.

The main executable may declare Cocoa once at compatibility version 1.0.0
if it imports nothing from that ordinal and directly links a validated AppKit
provider. Cocoa keeps its own ordinal. Space does not redirect Cocoa imports
to AppKit or implement Core Data. `check-foreign-syscalls.sh` boots a launch
probe with the unused dependency through its application callbacks and exit,
then checks that directing live imports to Cocoa fails before entry.

The personality maps a thin x86_64 macOS PIE at its preferred address, resolves
classic dyld bindings in private frames, then installs the final text/data page
permissions. It tracks up to 512 undefined imports by symbol and library ordinal,
and checks each has a completed bind before entry. An absent weak symbol in
a selected system library can bind to null at its matching nonlazy pointer.
A framework can also leave an absent weak class nil in a vacant, non-callable
`__DATA,__objc_classrefs` slot with `S_ATTR_NO_DEAD_STRIP`. This requires a
regular bind with no addend and a matching weak class declaration.
A missing strong symbol, an unavailable required library, or an incomplete
bind still refuses launch. Optional libraries and weak-definition coalescing
are not supported.
Its user-mode startup calls `LC_MAIN` with space-separated arguments,
an empty environment and a terminated Apple parameter vector. For current
packages, `apple[0]` is `executable_path=` plus the guest path. The same
read-only, non-executable page supplies `_NSGetExecutablePath`: too little
space reports the required byte count including NUL, and success copies the
path without changing the caller's capacity. This synchronous console path
supports byte input (Ctrl-D for EOF), serial stdout/stderr and process exit.
It does not run Apple's dyld or resolve general framework dependency graphs.
Developer ID verification, when requested, runs in the macOS packager, not
in the guest. See the [kind 34 boot contract](../sci-schema.md).
Use only trusted test programs: there is no preemption or general fault recovery.

`bash scripts/check-foreign-syscalls.sh` launches the [SDK-linked BSD `ppt`
utility](../fixtures/darwin-cli/README.md) twice in Space. It compares the actual
paper tape for `A B` and stdin bytes `00 ff`, exit status and the resumed shell.
QEMU needs an SSE4.1-capable guest CPU for this binary (the check uses Nehalem).
The same gate runs a macOS cross-build of unmodified BSD `echo`. Its `_printf`
import uses the guest libSystem formatter and writes to descriptor 1; no
shell command, host libc or additional kernel grant implements the utility.

The [ArithmeticProbe bundle](../fixtures/darwin-bundle-dylib/README.md) calls
a position-independent function in a separately linked Mach-O dylib. Space
looks up that import by its executable library ordinal and the dylib's export
trie, then maps the library text RX at a different address from the app.
`Space` and `Guest` produce `bac858f5` and `509cc37a`; supplying the
executable without its bundled library refuses launch before `main`.

The [RectProbe bundle](../fixtures/darwin-bundle-import/README.md) imports a
framework that itself imports CoreGraphics. Its app ordinal 1 selects
RectCheck; RectCheck's ordinal 1 selects CoreGraphics. The framework reads
all four fields of `CGRectNull` through its nonlazy pointer and calls
`CGRectIsNull` through its own x86_64 jump stub before computing
`c1c43225` for `Space` or `64184d93` for `Guest`. Both launches exit 0;
omitting the CoreGraphics record refuses launch. `_rect_checksum` executes
on the framework's second RX page, reads its seed from a separate literal
section on that page, and reads the bound pointer on its third, read-only page.
A copy with the older linker's RWX maximum still runs with RX text; changing
the initial protection to RWX refuses entry. The classic binder resolves
the lazy call pointer in private writable, non-executable memory before
entry. An alternate link of RectCheck reads its checksum seed and multiplier
through two rebased pointers in `__DATA,__const`; the client and its output
are unchanged. Another framework build binds the class of two Clang `CFSTR`
literals to CoreFoundation. The same client prints `4f50454e` (`OPEN`) and
`444f4e45` (`DONE`) from their rebased backing bytes on separate launches.
Before returning either value, the framework checks `object_getClass` on
its literal, looks up `NSObject` using a name in framework text and sends
`length` to that literal. The previous runtime exited 127 on both ordinary
launches. The framework can now read its own symbol table from `__LINKEDIT`.
Using that segment as an Objective-C name source still exits 127;
the next ordinary launch succeeds. Omitting
CoreFoundation refuses launch. The `RectCheck.static-class` variant defines
a hidden class, `RectFingerprint`, with no class export. Guest libobjc finds
it in the framework's class list, returns nil for a missing class, and calls
its compiled `+checksum:` method. The unchanged client prints `0e1c0631` for
`Space` and `0d45b12d` for `Guest`; both launches exit 0.

A [second SDK client](../fixtures/darwin-bundle-import/public-class.m) binds a
public class from the bundled framework into `__objc_classrefs` and imports its
metaclass through the nonlazy GOT. It compares the metaclass with
`object_getClass`, then sends `+mix:` to the imported class. The loader checks
the trie address against the framework's rebased class list and `isa`, both
40-byte class records, and both 72-byte `class_ro_t` records and their names.
These are guest data addresses, not call targets. A lazy bind, a declared stub
using either the symbol or its slot, or a mismatched class name or kind refuses
launch. This is the import shape of Spectacle's `SUUpdater` class reference;
it does not make arbitrary framework data exportable or demonstrate Sparkle startup.

The `RectCheck.class-load` framework lists its child before its parent, but
their compiled `+load` methods must run in the opposite order before the
client can compute either checksum. Both methods check `self` and `_cmd`.
The two launches print `acea350f` and `ac13e00b`, both exit 0. With the prior
loader both were refused before entry. A separate `RectCheck.category` build
overrides `-[NSObject init]` and adds instance and class methods with the same
selector. The unchanged client calls them through both `NSObject` and
`NSBundle`, and uses the existing `NSBundle` path method. The launches print
`0e1c0631` and `0d45b12d`, both exit 0, separated by an unknown selector that
exits 127. The earlier libobjc cannot handle the category and is refused
before entry. The loader still refuses non-lazy categories, dyld constructors,
unverified signed frameworks, reexports, chained fixups and a second bundled image.

`RectCheck.class-refs` sends messages through an imported `NSBundle` class
reference and a rebased local class reference. Two instances store different
words at a compiled ivar offset. An inherited method sends to its defining
class's superclass and reads the word from the original receiver. On two
launches the unchanged client prints `0e1cf9ce` and `0d454ed2`; both check
that the framework's writable `__bss` starts at zero. Without Foundation
the loader refuses the framework before entry.

The [dyld path client](../fixtures/darwin-execpath/README.md) runs with the
same `argv[0]` before and after packaging it in `Renamed.app`. The reported
path changes from `/execpath.macho` to `/Applications/Renamed.app/Contents/MacOS/Probe`.
These are guest launch names, not host paths, VFS mounts or storage grants.

The [bundle reader](../fixtures/darwin-bundle-read/README.md) opens the
packaged nib by its absolute guest path using macOS `open`, `read` and
`close`. Two opens have independent offsets. Reads copy bytes from the
immutable image into writable guest pages, at most 64 KiB per call. The
personality drops its file state on exit. Both descriptors may refer to the
same file or different files. Packaged files refuse write opens; no VFS
storage grant is added. This does not implement
`NSBundle` resource search, nib decoding, or a writable data container.

`NSTemporaryDirectory` checks for write and search access to `/tmp/` and
returns its guest NSString. `NSHomeDirectory` returns `/Users/guest`. The
Darwin personality assigns both roots to one linked activation, reserves
`/Users` against package entries and exposes no other accounts. The roots
share four RAM-backed rows for directories or files of up to 4 KiB each.
Files share two open descriptors with packaged files. Relative paths have
255 bytes below `/tmp/` and 250 below `/Users/guest/`, including separators. Directory traversal
requires owner search permission and changing a child name requires parent
write permission. Opens enforce owner read/write bits. An unlinked file remains
usable through its original descriptor; recreating its name creates a distinct
file. There are no executable files, directory descriptors, host paths or disk writes
in either root. The [SDK client](../fixtures/darwin-search-dirs/) leaves distinct
files named `probe` in both, then checks exclusive creation after normal and terminated runs.

By default each launch starts empty. `darwinrun --keep-tmp /tmp/name program ...`
selects one direct child after any display options. The personality checks
the realm's storage grant and a capability bound to the boot image's executable
record before restoring a private copy and again before saving it. Exit 0
commits the named file or its deletion. Other exits discard changes. Directories
are never saved. Up to four named files can survive in RAM until reboot;
a full store refuses a new name before entry. No other saved rows, host paths
or storage capabilities enter the guest. This assumes one immutable executable
per boot image, not a shared multi-user document store.

`mkdtemp` shares the guest `mkstemp` name generator and uses exclusive
`mkdir` with mode 0700. The [directory client](../fixtures/darwin-tempdir/)
checks creation, nested file I/O, `rmdir` on empty and nonempty directories,
activation reset, and failure without entropy. No host directory is created.

Linked `chdir` selects an existing guest directory for relative file operations.
The directory client changes into a private subdirectory, checks that failed
changes leave it selected, reads and unlinks a relative file, and verifies the
selection resets to `/` at relaunch. `getcwd` copies the path into a caller
buffer or allocates an independent guest snapshot for `getcwd(NULL, 0)` as
used at `0x10000a5c9` in Sloth. A short buffer returns `ERANGE`.
Removing the selected directory returns `EBUSY`.
Scratch paths still reject `.` and `..`. This does not change Space's own
working directory or expose the host filesystem.

`chmod` and `lchmod` change the nine permission bits on a named scratch file or directory.
Both use the same Darwin syscall because neither guest namespace contains
symlinks. Subsequent opens check the owner's bits; existing descriptors keep
their access. Execute bits do not enable execution. The personality rejects
set-id and sticky bits (`ENOTSUP`), changes to `/tmp` itself (`EPERM`), and
changes to packaged files or their ancestor directories (`EROFS`).

`fchown` checks the open descriptor, including after unlink. A scratch file
has one owner and group (both 0); each argument may name that ID or leave it
unchanged (`(uid_t)-1` or `(gid_t)-1`). A transfer returns `EPERM`, a sealed
file returns `EROFS`, and a closed descriptor returns `EBADF`. The
[SDK client](../fixtures/darwin-chmod/) exercises all three refusals. Sparkle's
updater calls `fchown` and checks `EPERM`.

Darwin libSystem walks one absolute bundle root with `fts_open`, `fts_read`
and `fts_close` (`$INODE64`, `FTS_PHYSICAL | FTS_NOCHDIR`). The walk sees only
the file paths selected at packaging. A private call copies one validated path
at a time into guest memory; the guest derives directories from those paths,
orders siblings with the caller's comparator and reads regular-file sizes
through its existing descriptors. The [SDK client](../fixtures/darwin-fts/fts.c)
checks preorder and postorder visits, nested siblings, independent walks,
descriptor exhaustion and missing files. This does not enumerate host files,
follow links, or include the private `/tmp` namespace.

`-[NSBundle pathsForResourcesOfType:inDirectory:]` uses this walk via the
selected CoreFoundation `BNDLRS01` helper. It returns an immutable +0 array
of absolute paths to directly contained regular files. A nil or empty directory
means the Resources directory; a nil or empty extension matches every file.
Matches are case-sensitive. Noncanonical subdirectories and missing matches
produce an empty array; a failed walk or more than 32 matches never returns a
partial result. Localization search and the class method are not implemented.

The [seek client](../fixtures/darwin-seek/README.md) uses `lseek` on those
same descriptors. A position past EOF is valid and does not extend the file.
A negative result or signed 64-bit overflow leaves the position unchanged.
Guest libSystem provides C-locale `strtoull`, so a client can convert a decimal
offset to 64 bits before seeking, as [XAR does for its TOC checksum](https://github.com/apple-oss-distributions/xar/blob/3efbc308e3699a4ab8258fd769f5853bae91a2dc/xar/lib/archive.c#L379-L405).

The [XAR SDK client](../fixtures/darwin-xar/README.md) opens unsigned flat
archives, enumerates filenames and properties, closes them and reopens them
in the same process. Boot record 37 supplies the [guest archive reader](../services/darwin-xar/README.md).
It rejects a readable archive with a damaged TOC digest and refuses missing
bundle files. It supports 32 ordinary files per archive and 64 KiB per TOC or
file stream. A client can also enumerate up to eight named subdocuments and
read up to 16 flat scalar properties per subdocument. It reads two independent
metadata records, checks a missing key, and enumerates the files on the same
handle. Main and a dispatch worker can keep two archives open at once.
Closing one leaves the other's iterator, file properties and subdocuments
valid. Nested properties are refused. SHA-1 detects corruption; it does not
authenticate a publisher. `xar_extract_tofile` writes an entry of up to
4,096 verified bytes to a caller-selected guest scratch file. Sealed bundle
files remain read-only. Signed archives are unsupported.

The [SDK stdio client](../fixtures/darwin-stdio/README.md) reads the same
bundle-file interface using `fopen`, `fread`, `feof`, `ferror` and `fclose`.
Each read-only stream owns one descriptor. Its position stays with the
descriptor; `ftell`, `fseek` and `fseeko` use that same 64-bit offset. A
successful seek clears the stream's EOF indicator. A refused seek leaves
the position and EOF unchanged. The
[stderr client](../fixtures/darwin-stderr/) uses the SDK's writable `stderr`
variable, checks `fileno(stderr) == 2`, and writes binary items with `fwrite`
and single bytes with `fputc`. These are unbuffered guest operations over the
existing descriptor write; they do not make bundle files writable. Buffered
stdio and general formatted stream output remain unsupported.

The same gate runs an [SDK-linked geometry client](../fixtures/darwin-geometry/README.md).
Boot record `22` supplies an optional read/execute page implementing all eleven
CoreGraphics imports in Spectacle 1.2: the six `CGRectGet…` accessors,
containment, equality, intersection, the null test and `CGRectNull`. A separate
test binary compared the predicates and intersection for 576 rectangle pairs
on Space and macOS 27.2; the results matched. Each import resolves only in its
declared library. A missing page or mismatched library ordinal refuses launch,
even if the requested symbol exists in another library. Run paths are parsed
as metadata only. No framework search or drawing API is implemented.

The [main bundle client](../fixtures/darwin-main-bundle/main-bundle.m) uses
the SDK's `+[NSBundle mainBundle]`, `executablePath`, `UTF8String` and `length`.
With counted libobjc, Foundation owns one reference to the main bundle for
the launch. Copying and releasing a Block that captures it uses ordinary
NSObject ownership; an independently allocated bundle still deallocates on
its last release. The copied Block reads the standalone or renamed bundle path;
`NSString.length` counts UTF-16 units, not UTF-8 bytes. Bundle resource
enumeration, `Info.plist` dictionaries and general NSString operations are
not implemented. Returning a path does not grant filesystem access.

Spectacle's `__cfstring` section has 269 pointers bound to CoreFoundation's
`___CFConstantStringClassReference`, including the literal keys passed to its
JavaScript context. Record 29 exports that class. The [literal string
client](../fixtures/darwin-constant-strings/README.md) sends `length`,
`characterAtIndex:`, `UTF8String` and `getCString:maxLength:encoding:` to
Clang's ASCII and UTF-16 literals. The last method supports UTF-8 only.
Lengths and indices count UTF-16 units; conversions preserve embedded NULs.
ASCII literals return their own bytes. Converted UTF-16 literals share a
bounded per-launch cache; exhausting it returns NULL, not a truncated string.
An out-of-range index exits 127 (no Objective-C exception runtime). This
does not implement dynamically created strings.

The optional JavaScriptCore provider runs MicroQuickJS in the x86_64 guest.
[SDK-linked clients](../fixtures/darwin-javascriptcore/README.md) call the C API
on main and on a dispatch worker. Both threads evaluate scripts against the
same globals; the provider serializes engine calls. The Objective-C `JSContext`
and `JSValue` bridge can also run on both threads with `JSC2` and a worker-capable
libobjc. The [worker client](../fixtures/darwin-javascriptcore/objc-worker.m)
shares a context, re-enters evaluation while copying source bytes and retains
a thrown value across a worker clear and a context release. It supplies its
own source objects and does not load Foundation. A copied main-queue Block keeps
its captured `JSContext` alive after the caller releases it. On counted libobjc,
only final deallocation releases the engine slot for another context.
The Objective-C client evaluates successive literal strings against the same globals,
reads numerical results, inspects a thrown value through `context.exception`,
clears it and resumes. The bridge counts UTF-8 bytes before copying a literal;
it does not use its UTF-16 length as a byte count. One live context is supported;
JS values are rooted for that context's lifetime. A copied `exceptionHandler`
receives uncaught exceptions after the engine returns and can re-enter evaluation.
There is no general ARC, keyed subscripting or native callback from inside JS.

The [SDK-linked Objective-C client](../fixtures/darwin-objc/README.md) uses
two more optional guest RX pages. Record `23` implements Foundation's
`NSInsetRect`, including negative result dimensions. Record `24` implements
`objc_msgSend` over static x86_64 ObjC2 class and metaclass records in the
executable. The client calls its own method implementations, including an
inherited method that sends a second message to the original receiver. A nil
scalar send returns zero; an unknown selector terminates this activation with
status 127 rather than invoking Cocoa exception handling. The dispatcher does
not realize classes, run `+initialize`, or manage lifetimes. It can look up
methods from one bundled framework category without mutating the target class.
`objc_getClass` and `objc_lookUpClass` search the executable and bundled
dylib's static class lists and selected provider exports by name; a miss returns nil.
`objc_getRequiredClass` searches the same lists and terminates the guest on a miss.
The [ARC client](../fixtures/darwin-arc-ownership/ownership.m) checks both kinds of
class and uses `objc_retainAutorelease` with overridden ownership methods and nested pools.
There are no class-handler callbacks. The same Mach section walk serves
`objc_getProtocol`. In the SDK framework, lookups of two different names return
their respective `@protocol` pointers and a third name returns nil.
`protocol_getName` returns the name from each registered guest record. No
protocol conformance or method-description API is implied.
`objc_msgSendSuper2` starts at the superclass of the
method's defining class, even when a further subclass inherited that method.
Both scalar sends and the x86_64 `objc_msgSend_stret` / `objc_msgSendSuper2_stret`
variants use the same method lookup. For a large structure such as `CGRect`,
the method writes its result to the caller's buffer and still receives the
original `self`. This supports the calling convention used by Spectacle's
`[result toRect]`, not the JavaScriptCore implementation of `toRect`. These
lookups run in the guest; they neither register an SCI service nor grant access
to one.

`objc_allocateClassPair` reserves a class and metaclass in the guest's private
object arena. A pending class reserves its name and accepts metadata edits;
it cannot receive messages or serve as a superclass until `objc_registerClassPair`
publishes it. Up to eight pairs can live in one launch, subject to arena space.
The [class-pair client](../fixtures/darwin-class-pair/) checks inherited dispatch,
distinct indexed bytes on the class and metaclass, and refusal before registration.
`object_getIndexedIvars` returns the address after a non-Swift class header or
after the word-aligned layout of an ordinary instance. It neither allocates
extra bytes nor promises that the returned address can be written. The client
writes only the 17 bytes it requested on each class header; it checks the
instance address without dereferencing it.

`objc_initializeClassPair` uses the same registry and registration rules, but
keeps the caller's class and metaclass addresses. This implementation accepts
two nonoverlapping, pointer-aligned, zeroed 256-byte buffers in the main
executable's writable `__DATA,__bss`. It does not accept framework, stack or
heap storage. The [in-place client](../fixtures/darwin-inplace-class-pair/main.m)
checks these identities through registration, inherited dispatch and rejection
of messages to pending classes or copied headers.

`objc_constructInstance` writes the registered class into caller-owned storage
and invokes each class's own Objective-C++ constructor, superclass first. It
does not call `+alloc`, send `-init`, or take ownership of the buffer. This
subset admits writable image storage, a guest stack, and existing counted
instances of the same class. The [SDK client](../fixtures/darwin-construct-instance/)
checks the returned address, constructor order, ivars and adjacent canaries.

`objc_copyClassNamesForImage` returns the static Objective-C class names from
the executable or its bundled framework, selected by the image's absolute path.
The caller frees the pointer array; the names remain in the guest image. The
[two-image client](../fixtures/darwin-image-classes/) verifies that classes
from the other image, provider classes and runtime-created classes stay out.

`class_addMethod` adds up to six methods per launch across registered or pending classes
and metaclasses. It can override an inherited method but returns `NO` for a
method the target already owns, including a category method. The same lookup
serves dispatch and `instancesRespondToSelector:`. This subset borrows
nonempty selector and type strings from immutable guest image memory. It
accepts implementations in an executable `__text` instruction section of the
main or bundled Mach-O; read-only constants in the same RX segment do not
qualify. The [SDK client](../fixtures/darwin-add-method/) checks instance and
class dispatch separately and verifies that an unsuccessful addition leaves
the previous implementation in place. No class metadata is patched.

`class_replaceMethod` changes an own method and returns the previous callable
IMP. Replacing an inherited method instead adds an override and returns null.
`method_setImplementation` preserves the method handle and type encoding.
Static replacements share the six registration slots; updating an existing
slot consumes none. Replacement uses the same instruction-section check as
registration. The [class reflection client](../fixtures/darwin-class-reflection/)
also checks inherited method and ivar identity, instance sizes, metaclasses,
ivar offsets and the declaring class's strong-ivar layout.

`class_addProperty` copies the name and ordered attribute encoding into the
guest's object arena. `class_getProperty` searches each class's added,
category and base properties before its superclass. An inherited property
therefore prevents a duplicate addition. `property_getName` and
`property_getAttributes` expose the metadata; no accessor method appears.
The [SDK client](../fixtures/darwin-add-property/) changes its input buffers,
checks the inherited metadata, fills the arena and starts a fresh activation.

Compiler-generated accessors use a separate ABI: `objc_getProperty`,
`objc_setProperty`, `objc_setProperty_atomic`, `objc_setProperty_atomic_copy`
and `objc_setProperty_nonatomic_copy` operate on a declared object ivar of a
counted guest instance. An atomic getter retains its result
before unlocking and autoreleases it in the caller's pool. Copy setters call
the guest's copy method outside the lock. The [accessor client](../fixtures/darwin-property-accessors/)
checks copy failure, inherited ivars and replacement while a worker holds the
old value. Block copying, custom ownership and writes to isa are unsupported.

`class_addProtocol` records adoption by one registered class. The C runtime
tests conformance through a protocol's parents, without inheriting the
superclass's adoptions. `class_copyProtocolList` returns only direct
adoptions in a separately allocated, null-terminated array. The [SDK
client](../fixtures/darwin-add-protocol/) checks these differences and frees
the copy after changing the class on Space and macOS.

The [NSObject client](../fixtures/darwin-objc-root/README.md) uses libobjc's
class and metaclass exports. Inherited `+alloc` uses the receiver's static
instance size, and the root `-init` returns that same instance. Inherited
`+new` sends `alloc` to the class and `init` to the result; overrides can
return a different object or nil. `object_getClass`, `objc_getMetaClass`,
`class_getName` and `class_getSuperclass` read the static class and metaclass
records in guest memory. They do not synthesize missing framework classes.
The client's subclass methods
read and write separate ivars. Exhausting the private one-page arena returns
nil without consuming the remaining space; a smaller allocation can still fit.
Root-allocated objects start with one reference. Final release calls the
receiver's `dealloc`; an override must reach the root implementation. That
implementation clears the isa and retires the address until launch teardown.
For ARC classes marked destructor-only, and manual-reference-counted classes
with compiler-managed weak ivars and that same flag, the root checks the chain and
then calls each class's own `.cxx_destruct` from subclass to superclass. Guest
compiler code releases strong ivars and unregisters weak ivars. Classes requiring
C++ constructors are still refused at root teardown. `objc_storeStrong`
retains the new value, writes the slot, then releases the old value. The arena
does not recycle storage during a launch. The [ARC client](../fixtures/darwin-arc-ownership/ownership.m)
checks that the claimed return value survives pool drain and that nested pools
release objects in reverse order. Main and the worker each have room for 16 pool
frames and 128 deferred releases. Stale tokens, cross-context pops and overflow
stop the guest. There are no implicit pools.

The [ARC weak client](../fixtures/darwin-weak-storage/) checks the actual pointer
cells on the stack, in writable image data and inside a root-allocated instance.
A retained weak load takes a reference before final release or returns nil.
Final release clears the registered cells before sending `dealloc`, including
when a worker drops the last reference. This subset refuses custom ownership,
weak hooks and arbitrary heap cells; class objects are not weak referents.

`object_getIvar` and `object_setIvar` accept an object-typed ivar declared by
the live, counted receiver's class or a superclass. The declaring class's
layout determines whether a write retains the value, records a weak reference,
or simply assigns the pointer. The [SDK client](../fixtures/darwin-object-ivar/)
observes weak reads surviving until pool drain, then returning nil. A descriptor
from an unrelated class is refused even if its byte offset matches.

The [AppKit client](../fixtures/darwin-appkit/README.md) imports the
`NSApplication` class and `NSApp` variable from AppKit (record 27). The
variable starts nil; `+sharedApplication` stores the singleton there.
Direct and named class sends return the same object. Its `delegate` and
`setDelegate:` methods read and write the receiver's non-retaining slot.
The test writes and restores `NSApp`, leaves both pointers occupied, and
launches again to check that the new process starts with neither value.
All three methods execute in guest user mode. The [SDK launch probes](../fixtures/darwin-application-main/)
call `NSApplicationMain` with a compact delegate nib and the complete Spectacle
1.2 main nib. AppKit uses private, read-only guest file mappings for the
UTF-8 XML manifest and selected nib. It closes each descriptor after mapping,
unmaps the archive before custom initialization and maps it again to recheck
bindings before calling setters. The nib can span up to 1 MiB without using
the guest's main stack for the file. CoreFoundation can read an ASCII
bundle identifier alongside UTF-8 metadata, but its inline plist strings
still reject non-ASCII values rather than treating bytes as UTF-16 units.
AppKit links the read-only nib reader directly. It checks the classes,
writable typed properties and target method ABIs, connects the graph,
sends `awakeFromNib` and posts both launch notifications. The launch still
requires CoreFoundation for menu values. Its retired `NIBDATA1` slot is
zeroed so older AppKit images refuse it and bundle exports keep their offsets.
Without a startup-visible window, AppKit drains the startup pool after both
notifications and enters libSystem's main dispatch loop. With one visible
window, AppKit instead keeps the launch pool live and waits for focused input
after the callbacks return. With the worker page and libSystem's private
`TRN1` entry, each iteration runs at most one ready main-queue block outside
the queue lock, repaints after a callback and waits at most one tick for
input. A nested autorelease pool drains temporary guest objects on every
startup turn, including callbacks that change the seat generation. Without
it, selecting and clearing rows before filtering exhausted temporary storage
and Sloth exited 127. This shares the ready-job ordering of `dispatch_main`. The startup
popup test requires a queued main-thread block before the guest action.
The [connected SDK guest](../fixtures/darwin-application-main/connected.m)
returns from launch, edits a search field through its delegate, then quits
by pointer and, after relaunch, by keyboard. `modalWindow` stays nil.
This checks a single nonmodal window, not nested dialogs or general painting
of outline rows and popups.

The [AppKit SDK client](../fixtures/darwin-app-notifications/) reads the
did-become-active and will-terminate names, plus the workspace power-off,
mount, volume rename and unmount names. All six names match their SDK
symbols; the recycle operation contains `recycle`, as measured on macOS 27.2.
The client sends `length` and `UTF8String` to each object. These imports need
the packaged Foundation NSString provider; the singleton and delegate still
work without it. Reading the constants does not recycle files, register an
observer or deliver power or volume events.

The [alert client](../fixtures/darwin-alert/) allocates two `NSAlert` objects.
Both text properties start as empty NSStrings. Each setter copies the new
string before releasing the old one: changing the source after assignment
does not change either alert. The text probe itself creates no window.
`runModal` supports a single button (default OK) on the focused work loan.
The alert owns its window, which holds the copied labels and button. Its
style selects the title. A focused click, Space or Return yields
`NSAlertFirstButtonReturn`. While the window is modal, its termination
prevention flag blocks `terminate:`. Additional buttons, nested event loops
and multiline text layout are unsupported.

The [Foundation keys client](../fixtures/darwin-foundation-keys/) reads
three error domains, four NSError userInfo keys and eight file attribute keys
and values as distinct, immutable NSStrings. It also checks all 32 bytes of
`NSZeroRect` as a direct aggregate, not a pointer slot. The strings use the
Foundation values rather than assuming each symbol spells its value:
for example, `NSURLErrorFailingURLErrorKey` contains `NSErrorFailingURLKey`.
Reading `NSFileModificationDate` provides a dictionary key, not a timestamp.
Reading these constants does not inspect a file, change its permissions or
construct an NSError.

The same client reads `NSURLIsAliasFileKey`, `NSURLIsDirectoryKey` and `NSURLVolumeNameKey` from
CoreFoundation (their provider in the macOS 10.12 SDK). Each is an immutable
NSString that both Objective-C and the CFString API can read. The corresponding
`kCFURL` exports refer to the same guest objects. Reading the volume name key
does not query a mounted volume.

For `NSURLVolumeNameKey`, `getResourceValue:forKey:error:` first checks the
file URL with guest `statfs`. It then finds the longest matching mount at a
path boundary and returns its final component, or `/` for the sealed root.
The result is autoreleased. An omitted resource produces a nil value and
`NSFileReadNoSuchFileError` even when its parent is visible. Other keys
are unsupported by this method. This does not extend the separate sealed
`FSRef` lookup to scratch files or cache resource values.

The [NSLog SDK client](../fixtures/darwin-nslog/) writes message bodies to
guest stderr. Foundation accepts literal text, `%%`, signed 32-bit `%d`
and `%@`. Both NSString formatting paths check mixed object and integer
arguments through `INT_MIN` on the stack. Foundation sends
`description` to non-nil objects and formats nil as `(null)`. Unsupported
conversions and bodies larger than 4095 UTF-8 bytes stop the guest with status
127 before writing the line. No timestamp, host logging or log file is implied.
The variadic entries save only integer argument registers
to fit the XML build's 16 read-only executable body pages. Adding floating-point
conversions would also require saving the XMM arguments at those entries.
`-[NSString initWithFormat:arguments:]` uses the same bounded conversions
with the caller's x86-64 `va_list`, copies the result without a trailing
newline, and rejects embedded NULs in the concrete C-string representation.
`+[NSString stringWithFormat:]` returns the same result autoreleased. The
[SDK client](../fixtures/darwin-nslog/) checks six objects across register
and stack arguments and retains the result through a pool drain.

[`NSSearchPathForDirectoriesInDomains`](../fixtures/darwin-search-dirs/) searches the activation's read-only
namespace. A local `NSApplicationDirectory` or `NSAllApplicationsDirectory`
search returns `/Applications` only when Darwin `access` finds that directory.
The home starts without a cache directory; the result for a user cache search
is an empty NSArray, not nil or a writable host path. Both results are
immutable guest objects supporting `count` and `objectAtIndex:`. An invalid
index stops the guest with status 127; Objective-C range exceptions and
general-purpose Foundation collections are not implemented by this subset.

`NSFileManager` uses the same search check and selected CoreFoundation `NSURL`
implementation for both directory APIs. Sloth's `URLsForDirectory:inDomains:`
request for local applications returns an empty array if the directory is
absent. Otherwise `objectAtIndexedSubscript:` retrieves its file URL with
the same bounds checks as `objectAtIndex:`. The [SDK client](../fixtures/darwin-search-dirs/)
keeps the array across a pool drain, then the URL across array release.
For the single-directory method, the following error rules apply.
User Library and Application Support lookups return nil and, if
requested, an `NSError` (`NSCocoaErrorDomain`, `NSFileNoSuchFileError`).
`create:YES` does not grant a writable parent or substitute `/tmp`. Other
directory/domain combinations outside this slice return an unsupported-error
result; the method does not implement item replacement or create directories.

[`NSSelectorFromString`](../fixtures/darwin-selector/) returns the address of
a matching compiler-emitted selector name, not a pointer into the caller's
NSString. It searches the read-only `__TEXT,__objc_methname` section of the
executable and its inspected framework. A name of 1–255 UTF-8 bytes must
identify one complete entry in each image where it occurs. If both images
contain the name, forward lookup returns the executable's entry. It does not
rewrite either image's compiled references. Unknown names and ambiguous entries
within one image still stop the guest with status 127. Lookup does not register
new names or call the method.
Guest libobjc's `sel_getUid` uses the same lookup without loading Foundation.
It accepts a C string and returns the compiled selector, or null for a null name.

The same client round-trips `NSStringFromClass` through `NSClassFromString`
for classes in its executable, framework and libobjc. Lookup uses the guest
class registry. Empty names, names over 255 UTF-8 bytes, embedded NULs and
unknown classes yield nil. `NSStringFromSelector` accepts a selector entry from
either Mach image, not a C string with the same spelling. Both return NSString
objects that borrow read-only name bytes. Repeating a query consumes no more
object space, and the strings remain usable when ordinary `+alloc` returns nil.
This subset does not support metaclasses, Swift name demangling or selectors
created dynamically. Invalid inputs stop this activation rather than returning
invented text.

The [NSView client](../fixtures/darwin-view/README.md) constructs two views,
one an SDK-compiled subclass that calls `[super initWithFrame:]` as Spectacle's
shortcut recorder does. It reads their frames by value and moves or resizes
each without changing the other. This is logical geometry in guest memory;
it does not create a window, draw pixels or receive events. The subset accepts
finite coordinates and nonnegative finite sizes. An invalid initializer returns
nil; an invalid setter leaves the previous frame untouched.

The [AXValue client](../fixtures/darwin-axvalue/README.md) uses ApplicationServices
to copy a point, size, rectangle, range or AX error into an opaque guest value.
CoreFoundation supplies type identity, retain and release. One activation has
64 slots shared by AXValue, CFData, CFArray, digest transforms and Authorization
Services objects. Creation reserves a slot before writing its payload. Last
release hides the object and keeps the slot reserved until its children,
heap storage and open descriptors have been released. The [slot lifetime
checks](../fixtures/darwin-cfdata/README.md#shared-slot-lifetime) exercise
contended counts and cross-provider allocation on host threads. With the
`AXW1` ApplicationServices revision, a [Space dispatch worker](../fixtures/darwin-axvalue/README.md#dispatch-worker)
can create AX values and read values held by main. CoreFoundation remains
outside that worker contract. Each mapped re-export needs its own worker ABI.
The guest keeps one rectangle alive across 1,024 temporary allocations and
checks that a wrong-type read leaves its output untouched. This implements no
access to another app's windows. `AXUIElementCreateApplication` creates an
opaque guest reference whose pid and CF type can be queried without contacting
the target process. `AXIsProcessTrustedWithOptions(NULL)` returns false:
linked Darwin activations receive no accessibility client grant. Options that
could request a system prompt remain unsupported. After local validation,
attribute reads and writes return `kAXErrorAPIDisabled` even for the caller's
own pid. Neither operation inspects or changes a window.

The [CFData client](../fixtures/darwin-cfdata/README.md) retains copied bytes
while reusing other slots. Up to 32 bytes fit inline. Larger copies use the
existing guest heap and can fail for lack of space. Only the default allocator
is supported. The [Security client](../fixtures/darwin-security/README.md)
digests empty data and `abc` through the SDK's synchronous transform API,
after releasing the original inputs. The [guest provider](../services/darwin-security/README.md)
uses Mbed TLS for SHA-1 and for public arithmetic in Sparkle's DSA verification
pipeline. Checking a signature against a supplied key does not decide trust.

An immutable [CFArray](../fixtures/darwin-cfarray/README.md) copies zero to
six pointers into one slot. The array owns that storage, not the elements.
Only the default allocator and null callbacks (or a version-zero table of
null callbacks) are supported. Other requests return NULL. `SecItemImport`
uses a separate owning array for the verifier's public key.

CoreFoundation also exports the SDK's two Boolean constants. Their values
are distinct, immutable references; neither uses a slot. `CFBooleanGetValue`
accepts just those references. `CFRetain` and `CFRelease` do not change their
lifetime. `+[NSNumber numberWithBool:]` returns these same objects; C-only
Boolean clients do not need an Objective-C runtime.

`CFUUIDCreate(NULL)` creates a version 4 UUID from two CPU random words in
guest user mode. The [SDK client](../fixtures/darwin-uuid/README.md) reads
its 16 bytes with `CFUUIDGetUUIDBytes` and retains the value across slot
reuse. No kernel call or new grant is needed. If RDRAND is unavailable,
bounded retries fail, the pool is full, or the allocator is not the default,
creation returns NULL. `CFUUIDCreateString(NULL, uuid)` copies the UUID into
an independently owned, uppercase `8-4-4-4-12` string. Its 36 ASCII bytes
and terminator fit in one guest slot. The C client borrows and copies those
bytes after releasing the UUID. Objective-C message sends for `length`,
`characterAtIndex:`, UTF-8 access, `retain` and `release` use the same object.

The [preferences client](../fixtures/darwin-preferences/README.md) sets,
copies and removes pending Boolean or immutable CFData values. Each key is
scoped to an explicit application ID or `kCFPreferencesCurrentApplication`
within one activation. Keys and explicit IDs can be compiler constant
strings or owned CF strings; lookup compares UTF-16 code units, not
addresses. Only `kCFPreferencesCurrentUser` and `kCFPreferencesAnyHost` are
supported. A copy retains the value independently of the entry. The guest
cannot read another process's preferences, and changes do not survive
relaunch. `CFPreferencesSynchronize` returns false without dropping pending
changes: the guest has no writable preference store.

`+[NSUserDefaults standardUserDefaults]` returns one guest object for that
current-application domain. `objectForKey:` borrows the stored value;
`setObject:forKey:` and `removeObjectForKey:` update the same entries as
CFPreferences, and `boolForKey:` reads stored Booleans (false when missing).
The store also accepts owned CF strings and snapshots ASCII literals and
concrete Foundation strings up to 1,023 bytes. `stringForKey:` returns a
stored string or nil without coercing numbers. The connected popup guest
exercises both a compiler literal and a menu title created at runtime.
The [SDK client](../fixtures/darwin-user-defaults/) checks both directions,
including a CFData copy that survives removal. With `PRV1` libobjc, the
getter takes a reference before unlocking the store. In an autorelease pool
the data survives removal until pool drain. Without a pool the context holds
one result until its next unpooled `objectForKey:` call or launch teardown.
Older single-context providers retain the original store-borrow semantics.
The worker additionally requires the marked CoreFoundation and XML Foundation
graph described below. Registration provides a fallback for missing keys;
there are no suites or persistent domain search.

For linked launches with a selected executable path, `objectForKey:` and
`boolForKey:` consult the guest's `KERN_PROCARGS2` snapshot first. The
supported argument domain is limited to `-key YES` and `-key NO` before
`--`. It skips the executable path and argv[0], writes no preference and
does not change `CFPreferencesCopyAppValue`. With PRV1, `fileURLWithPath:`
defers its result to the current pool so menu validation can release the
URL and its two strings before the next action.

For compiler constant strings, `CFStringGetCStringPtr` borrows the existing
ASCII bytes for ASCII or UTF-8 requests. It returns NULL for UTF-16 storage
instead of allocating or converting. The `CFStringGetCString` fallback copies
into the caller's buffer using the same UTF-8 conversion as the Objective-C
literal methods. ASCII output must be representable; both encodings need
room for the terminator.

The [FSRef client](../fixtures/darwin-fsref/) looks up a selected file or
its ancestor directory by exact absolute name (up to 78 path bytes). Neither
`FSPathMakeRef` nor `FSPathMakeRefWithOptions` consumes a descriptor. The
no-follow-leaf option sees the same entry: the package contains no symlink
objects. `CFURLCreateFromFSRef` rechecks the name and copies up to 48 path
bytes into a retained file URL. `CFURLGetFileSystemRepresentation` also needs
space for the NUL. A copied FSRef grants no access. `FSCopyObjectSync` checks
both references and refuses a regular file as a destination directory. A
valid directory returns `wPrErr`: no name, contents or output FSRef is written.
These name-based FSRefs do not identify mutable scratch files in `/tmp`.
Only default copy options are supported. `FSFindFolder` returns a local
Applications reference only if `/Applications` is a directory in the selected
namespace. The private home has no Trash. Looking up the user Trash returns
`fnfErr`; requesting its creation returns `wPrErr` and leaves the reference
unchanged. Other domain/type combinations return `paramErr`.

`CFURLCopyResourcePropertyForKey` rechecks a live file URL against the selected
bundle namespace. For the directory key it returns `kCFBooleanTrue` for a
directory and `kCFBooleanFalse` for a file. The alias key returns false for
both: this namespace represents neither Finder aliases nor symbolic links.
The caller can release either result. A compiler literal with the same text as
the exported key also works. Other keys and requests for a CFError on failure
are not implemented. The opaque result of `CFURLCreateFromFSRef` is not an
Objective-C receiver. File URLs made by `NSURL` also work with the filesystem
representation API; their names need not identify an existing file.

`FSGetCatalogInfo` rechecks the reference against the same namespace. It
returns the directory flag and a volume reference shared by the package's
files and directories. It supports either field, both or neither; the catalog
output is optional. The volume reference is not a Space handle. Other field
bits, Unicode name output and parent reference output return `paramErr` before
writing anything. The LP64 call ignores the legacy `FSSpec` argument.

The [session login-items client](../fixtures/darwin-login-items/) opens the
guest session list, copies its snapshot, releases the list and enumerates the
snapshot as an `NSArray`. The list is empty because this activation has no
startup service. An unknown list identifier returns null. Attempting to append
a guest file URL also returns null and leaves the seed and snapshot unchanged.
The virtual append position is not a list member: removing or resolving it
returns `paramErr`. None of these calls starts anything at login.

The [Carbon client](../fixtures/darwin-carbon-event/README.md) creates a
keyboard event, attaches a typed `EventHotKeyID`, and reads the direct object
with `GetEventParameter` as Spectacle's shortcut handler does. Eight events can
be live, each with up to four parameters of 96 bytes each. This is guest-owned
data: it neither registers a shortcut nor receives a keypress from the seat.
With a worker-capable Carbon provider, a [dispatch worker](../fixtures/darwin-carbon-event/worker-event.c)
can retain an event created on main and read its parameter after main releases
its reference. Both threads allocate from the same eight slots.

The guest can request a symbolic shortcut mode, read the newest outstanding
request, and withdraw an older request by token. As on a Mac without assistive
device access, disabling shortcuts in this stack does not disable seat shortcuts.

The [CoreServices client](../fixtures/darwin-key-layout/README.md) calls
`UCKeyTranslate` to get a key's display label from caller-supplied keyboard
layout tables. Carbon's `LMGetKbdType` selects a generic ANSI keyboard; the
key code and modifier state then select the output character. The
[TIS client](../fixtures/darwin-key-layout/input-source.c) also reads the
guest's installed US ANSI tables as borrowed CFData from either copied layout
source. Both sources describe the same fixed keyboard; they neither discover
the host layout nor deliver events, handle dead keys or register hot keys.

The [QuartzCore client](../fixtures/darwin-quartzcore/README.md) creates two
`CATransition` objects using the inherited `CAAnimation` factory. Their default
type is fade and subtype nil. Each stores its own type and subtype; the eight
standard string constants are immutable Foundation objects. The [Inlang methods](../services/darwin-quartzcore.in)
check each object against its property's constant table without reading caller
memory. The [guest ABI](../services/darwin-quartzcore.asm) owns the tables,
Objective-C dispatch and unsupported-value exit. With worker-capable XML Foundation it also supports constructing
and editing separate transitions on main and the default dispatch worker. The
transition fields live on each instance; the constants are shared read-only.
These descriptors do not schedule or render an animation.

The [IOKit client](../fixtures/darwin-iokit/README.md) uses three public
`IODataQueue` functions to inspect, copy and discard records from its own
ring. A short buffer reports the required size per the 10.12 SDK contract
and leaves the entry available for retry. Entries can wrap or start at odd
byte offsets. The provider supplies no devices, notification ports or input
events. The client runs twice with record 35 and is refused without it.

The [bzip2 client](../fixtures/darwin-bzip2/README.md) calls the same three
stream-reading functions Sparkle imports. With `BZIP2_DIR` set to a checkout
containing [bzip2 1.0.8](https://github.com/libarchive/bzip2/tree/6a8690fc8d26c815e798c588f796eabe9d684cf0),
record 36 runs the upstream decoder in guest memory. The SDK client verifies
each output byte across short reads, closes and reopens with a pre-read
prefix, and distinguishes truncation from a block CRC error. The provider
supports two open decoders within the same 4 MiB workspace. A worker can
continue reading its own stream after main closes the other reader, or vice
versa. Neither compression nor file writes are available.

[Spectacle 1.2](https://github.com/eczarny/spectacle/releases/tag/1.2) opens
its accessibility dialog on the verified graphical profile. The
[signed-release check](../fixtures/darwin-dialog/README.md#testing-the-signed-release)
exercises focus, Quit and relaunch. The packager
resolves `@rpath/Sparkle.framework/Versions/A/Sparkle` to the bundle's own
498,448-byte x86_64 library. Without verified provenance, even with WebKit
and all other declared libraries selected, Space reports `cannot bind library
@rpath/Sparkle.framework/Versions/A/Sparkle`. Its header plus load commands
span 4,112 bytes inside a 64-page text segment. The segment's RWX maximum
and RX initial protection are accepted. Its text uses the six-byte call stub
format exercised by RectProbe. Its `__DATA` starts with nonlazy pointers in
`__nl_symbol_ptr` and `__got`, then lazy pointers. The first table contains
the `dyld_stub_binder` import and an absolute null entry. QEMU watchpoints
on the same release show inspection passing the 30-entry `__objc_classlist`
and the four-entry `__objc_nlclslist`. The loader also passes `__objc_catlist`:
its one entry declares `-attributesAsDictionary` on `NSXMLElement` in the
`SUAppcastExtensions` category. Inspection passes `__objc_protolist` (nine
protocol pointers) and `__objc_protorefs` (two references). The section
profile now admits its 66 class references (43 imported and 23 local), 17
local superclass references, 760 bytes of ivar offsets and 688 bytes of BSS.
Its final `LC_CODE_SIGNATURE` references 16,064 bytes at framework offset
482,384. Default packaging leaves its signed framework ineligible. With
`--verify-developer-id`, macOS verifies the unmodified release and the
specific Sparkle it seals. Changing one framework code byte or ad-hoc
signing the outer app prevents packaging. The two successful builds (default
and verified) differ only in the kind 34 record's provenance word.

In QEMU the verified framework passes image inspection, including its local
STABS debugging records. Of 4,170 symbols, 3,889 are local, 15 are external
definitions and 266 are imports. The binder reads only the import partition.
It resolves four Authorization Services imports in Security, three `BZ2_bzRead*`
imports in libbz2 and the three incremental SHA-1 functions re-exported by
libSystem (ordinal 11). CoreFoundation (ordinal 13) supplies `_CFArrayGetCount`,
`_CFArrayGetValueAtIndex`, `_CFBooleanGetValue`, `_CFPreferencesCopyAppValue`,
`_CFPreferencesSetValue` and `_CFPreferencesSynchronize`. The binder then
resolves `_CFRelease`, `_CFRetain`, `_CFStringGetCStringPtr`,
`_CFURLCreateFromFSRef`, `_CFUUIDCreate` and `_CFUUIDCreateString`.
ApplicationServices (ordinal 12) re-exports CoreGraphics. Its
`_CGWindowLevelForKey` lookup now resolves to the same guest entry as a direct
CoreGraphics import. Both Sparkle call sites pass key 5 (floating) and use the
signed result as the argument to `setLevel:`. The query returns 3; it does not
order any Space windows. The provider supports the 21 public macOS 10.12 keys,
using values measured on macOS 27.2. Keys outside that public range stop the
guest rather than inventing a level. CoreServices (ordinal 14) resolves
`_FSCopyObjectSync`, `_FSFindFolder`, `_FSGetCatalogInfo` and
`_FSPathMakeRefWithOptions`. AppKit (ordinal 1) resolves `_NSApp` to the
guest address of the writable application pointer, not the class or the
singleton itself. It also resolves `_NSApplicationDidBecomeActiveNotification`
and `_NSApplicationWillTerminateNotification` to read-only pointer slots.
Foundation (ordinal 2) resolves the next eight imports, `_NSCocoaErrorDomain`
through `_NSFileTypeSymbolicLink`. AppKit resolves the weak `_NSFontWeightRegular`
import to a read-only `CGFloat` containing positive zero, as on macOS 27.2.
The [SDK client](../fixtures/darwin-font-weight/) reads the value, not just
its address. This does not select a font or render text. Foundation resolves
`_NSLocalizedDescriptionKey`, `_NSLocalizedFailureReasonErrorKey`, `_NSLog`,
`_NSOSStatusErrorDomain`, `_NSPOSIXErrorDomain`,
`_NSSearchPathForDirectoriesInDomains`, `_NSSelectorFromString`,
`_NSStringFromClass`, `_NSStringFromSelector`, `_NSTemporaryDirectory` and
`_NSURLErrorFailingURLErrorKey`. Sparkle resolves `_NSURLIsAliasFileKey` and
`_NSURLIsDirectoryKey` at CoreFoundation ordinal 13, then `_NSUnderlyingErrorKey`
from Foundation. At AppKit ordinal 1, lookups 53 and 54 resolve
`_NSWorkspaceRecycleOperation` and `_NSWorkspaceWillPowerOffNotification`.
Lookups 55 and 56 resolve the AppKit classes `NSAlert` and `NSApplication`.
Lookup 57 resolves CoreFoundation's `_OBJC_CLASS_$_NSArray` (ordinal 13) to
the same class used by Foundation's search-directory arrays. The [SDK array
client](../fixtures/darwin-array-class/) binds both the class and metaclass
without linking Foundation, checks their identities against runtime lookup,
and initializes an empty array. Lookups 58 and 59 resolve Foundation's
`NSAssertionHandler` and `NSBundle` classes. The [assertion handler client](../fixtures/darwin-assertion-handler/)
gets its handler from the executing thread's dictionary. Replacing the value
for `NSAssertionHandlerKey` routes both kinds of SDK assertion to the new
handler; removing it lets Foundation create a new default. The default failure
methods write a bounded description to guest stderr and exit 127 without throwing.
Lookup 60 resolves Foundation's `NSByteCountFormatter`. Sparkle allocates
this class, sets `zeroPadsFractionDigits` and sends `stringFromByteCount:`.
The [SDK client](../fixtures/darwin-byte-count/) runs those sends in guest
code. Its default file-style strings match the checked macOS `en_US` output;
other count styles, locale selection and general `NSFormatter` methods are
not implemented. Lookup 61 resolves Foundation's `NSCharacterSet` (ordinal 2).
The [SDK client](../fixtures/darwin-character-set/) queries immutable whitespace,
newline and combined sets using 16- and 32-bit membership selectors. This
does not implement arbitrary sets or NSString trimming. Lookup 62 resolves
CoreFoundation's `NSData` at ordinal 13. Sparkle sends `dataWithBytes:length:`
and `data`. The [SDK client](../fixtures/darwin-nsdata/) uses both and checks
copied bytes and shared retain/release through NSData and CFData. Convenience
objects live until activation teardown; no autorelease pool, Base64 initializer
or URL writer is implemented. Lookup 63 resolves `NSDate` at ordinal 13.
The [SDK date client](../fixtures/darwin-nsdate/) creates explicit dates
through either NSDate or CFDate, subtracts fractional seconds in both directions
and reads the same distant past and future as on macOS 27.2. Sparkle also sends
`+[NSDate date]`; this remains unsupported because no wall-clock service is
bound to the guest. Lookup 64 resolves `NSDictionary` at the same ordinal.
Sparkle calls `dictionaryWithObjects:forKeys:count:`. The [SDK dictionary
client](../fixtures/darwin-dictionary/) checks an empty dictionary, both lookup
selectors, and a retained NSData after the input arrays are overwritten. This
subset compares string keys by counted UTF-8, copies keys and retains values.
It does not implement arbitrary key equality, enumeration or CFDictionary bridging.
Lookup 65 resolves `NSError` in Foundation (ordinal 2). Sparkle sends
`errorWithDomain:code:userInfo:`. The [SDK error client](../fixtures/darwin-nserror/)
uses the factory and initializer, reads each error's signed code, domain and
user info, and retrieves a caller-supplied localized description. Space does
not generate missing descriptions, run localization providers or attempt
recovery. Lookup 66 resolves `NSException` in CoreFoundation (ordinal 13).
Sparkle uses `+[NSException raise:format:]`. The [SDK exception client](../fixtures/darwin-exception/)
reads distinct exceptions' names, reasons and user info, then tests the
formatted raise in a separate activation. Space writes the reason through
guest stderr and exits 127; Foundation's formatted raise does not call
`objc_exception_throw` or generate a stack trace. Lookup 67 resolves `NSFileHandle` in Foundation (ordinal 2).
Sparkle requests standard output, standard error and a read handle for a path.
The [SDK client](../fixtures/darwin-file-handle/) uses the returned descriptors
to write to both streams and independently read two opens of a selected file.
An unselected sibling returns nil. Closing an old handle twice does not close
its replacement. This does not launch tasks or redirect another process's I/O.
Lookup 68 resolves `NSFileManager` in Foundation (ordinal 2). Sparkle sends
`defaultManager`, `fileExistsAtPath:` and `isWritableFileAtPath:`. The
[file manager client](../fixtures/darwin-file-manager/) distinguishes a
selected read-only resource from its omitted sibling and observes `/tmp`
creation, mode and unlink through the same singleton. This does not implement
Sparkle's separate requests for file attributes or removal through Foundation.
Lookup 69 resolves `NSFont` in AppKit (ordinal 1). Sparkle requests the system
font size and a regular-weight font with equal-width digits. The [SDK font
client](../fixtures/darwin-font/) gets the same point sizes on macOS and Space.
On Space it measures the bundled SpaceSans face: at 25 points each digit
advances 17 points, `I` advances 9 and `H` advances 16.5. No text is drawn.
Lookup 70 resolves `_OBJC_CLASS_$_NSImage` in AppKit (ordinal 1).
The icon-loading code looks up `CFBundleIconFile`, sends `pathForResource:ofType:`
with `icns` or nil, then tries `-[NSImage initWithContentsOfFile:]`. The main
bundle's resource-path lookup works; `objectForInfoDictionaryKey:` does not.
The [SDK client](../fixtures/darwin-resource-path/) resolves and opens selected
resources on Space and macOS. A separate guest probe resolved and read the
original `Spectacle.icns` (1,310,404 bytes, FNV-1a `73496a99`); omitting it
from the package made the lookup return nil. An [NSImage SDK client](../fixtures/darwin-image/)
checks the decoded 16×16 RGBA pixels of two classic `is32`/`s8mk` icon pairs
through `TIFFRepresentation`. With Spectacle's original icon, all 1,024 guest
RGBA bytes matched macOS `iconutil`'s 16×16 output (SHA-256
`4268642b14550b5964b0db3bf4bdb449d0f4024b8bf38700dd69e71cab113537`).
Space exposes only that representation and reports 16×16 points; native AppKit
reports 512×512 points for the full ten-representation icon. This does not draw it.

When both classic elements are absent, catalog-enabled CoreFoundation
can read one `ic11` PNG of up to 8 KiB. Its decoder shares PNG
chunk validation and scanline reconstruction with the ARM translator, but
inflates through the guest libz provider. Missing libz, invalid CRCs or
dimensions other than 32×32 yield nil. The decoder averages alpha over each
2×2 block and weights RGB by alpha for the 16×16 straight-alpha TIFF.

Spectacle's separate [status-item client path](../fixtures/darwin-status-item/)
uses `-[NSBundle imageForResource:]` to load the small 1× named rendition from
a selected Assets.car. AppKit can retain that template image and a menu, copy
the tooltip, and detach the item. No system status-item presenter is bound:
the item is not visible and cannot track menus. Display metadata and client
surface loans do not grant global input or permission to paint shell chrome.

Lookup 71 resolves CoreFoundation's `NSInputStream` (ordinal 13). Sparkle
sends `inputStreamWithFileAtPath:` and passes the stream to its signature
verifier. The [SDK stream client](../fixtures/darwin-input-stream/) reads
selected binary files through NSInputStream and CFReadStream on the same
cursor, opens a second independent cursor, and checks EOF and missing-file
errors. This is synchronous regular-file input; it does not implement
run-loop scheduling or Security's read-transform verification pipeline.
Lookup 72 resolves `NSInvocation` at CoreFoundation ordinal 13. Sparkle
packages a void method with one or two BOOL arguments for a delegate to
invoke later. The [SDK client](../fixtures/darwin-invocation/) changes the
original argument bytes, invokes the saved messages and checks both target
objects after each send. Libobjc looks up the method's encoding without
calling it. Foundation copies the explicit arguments and checks the target's
signature at invocation time. This subset does not marshal general method
returns, object arguments or structures, or perform an app update.
Lookup 73 resolves `NSLayoutConstraint` at AppKit ordinal 1. Sparkle constructs
two top-to-bottom equalities with gaps of 8 and 12 points. The [SDK client](../fixtures/darwin-layout-constraint/)
binds the same class through Foundation. On macOS and Space it checks the
endpoints, attributes, multiplier, constant, priority and inactive state,
then edits one constraint without changing the other or either view's frame.
Space supports detached equalities between top/bottom or width/height attributes
with multiplier 1, including a width or height with no second item. It does
not install or solve constraints. The client installs and removes a width
constraint on macOS; on Space the same `addConstraint:` send exits 127.
Lookup 74 resolves `NSMutableArray` at CoreFoundation ordinal 13. Sparkle's
unarchiver classes pass themselves to `registerImplementation:` during `+load`;
the method appends each class to a mutable array. The [SDK client](../fixtures/darwin-mutable-array/)
checks independent arrays, duplicate elements in order, one retain per insertion,
and the matching releases on removal and final array release. Static class
objects can be elements; their class-side `retain` and `release` do not extend
the lifetime of ordinary instances. Guest arrays inherit `count` and indexed
reads from `NSArray` and hold up to 32 elements. The `+array` and
`+arrayWithObjects:count:` factories still keep their initial references
until activation teardown. Allocated arrays inherit libobjc's root count.
Their `dealloc` releases the elements and any spilled snapshot storage
before calling super. Sealed search results and XML attribute lists are
launch-lifetime views, not counted instances. The [atomic property probe](../fixtures/darwin-array-arguments/)
uses explicitly autoreleased `new` and `copy` results to verify identity,
replacement and the last element release at getter pool drain. The atomic
accessor still rejects custom retain and release methods.
`mutableCopy` and `mutableCopyWithZone:` (null zone) create independent
mutable arrays. `addObjectsFromArray:` holds an immutable source or snapshots
a mutable one before insertion, so appending an array to itself visits each
original element once. Each insertion uses the existing retain and mutation
checks.
Removing at `count` terminates the client with status 127 rather than raising
the catchable `NSRangeException` provided by macOS.
Lookup 75 resolves `NSMutableCharacterSet` at Foundation ordinal 2. To filter
a version for use in a filename, Sparkle adds `.-()` to the alphanumerics,
inverts the set and trims the ends of the version string. The [SDK client](../fixtures/darwin-mutable-character-set/)
checks this sequence, including independent sets and snapshots. On both macOS
and Space, `! (1.2/#beta-7) ?` becomes `(1.2/#beta-7)`; interior characters survive.
Scalar membership and UTF-16 trimming differ: a set containing 🚀 does not
contain its individual surrogate units, so trimming `🚀A🚀` with it leaves it unchanged.
The [alphanumeric table](../fixtures/darwin-character-set/README.md#alphanumeric-membership-data)
matches macOS 27.2 membership through U+10FFFF. Guest libSystem owns the
packed scalar table and its `ALN1` lookup. Foundation owns whitespace,
newlines, exceptions and inversion. Guest sets support up to 64
individual exceptions to the built-in groups. Factory and trim inputs are
bounded to 4,095 UTF-8 bytes; a trimmed copy cannot contain an interior NUL.
`bitmapRepresentation` remains unsupported. No kernel or loader change was needed.
Lookup 76 resolves `NSMutableData` at CoreFoundation ordinal 13. Sparkle's
`_temporaryFilename` appends a NUL-terminated path and requests writable bytes
for `mkstemp`. Guest libSystem replaces trailing `X` characters in that buffer
and opens the name read/write with exclusive creation and mode 0600. It uses
the existing private `/tmp` namespace. Packaged paths remain read-only. When
the CPU cannot provide random bits for a suffix, the call fails with `EIO`.
The [SDK client](../fixtures/darwin-mutable-data/) checks two independent files
on Space. Its original buffer test on macOS
27.2 and in Space grows a buffer to 548 bytes, reads its mutations through
CFData and verifies that an immutable copy remains unchanged. `resetBytesInRange:`
works on macOS but stops the guest with exit 127 in Space.
Lookup 77 resolves `NSMutableDictionary` at CoreFoundation ordinal 13. Sparkle's
`attributesAsDictionary` creates a dictionary and sets each attribute's value
by name. Foundation owns the dictionary; CoreFoundation re-exports its class.
The same [SDK client](../fixtures/darwin-mutable-dictionary/) on macOS 27.2 and
Space replaces a value via an equal but distinct string key, keeps separate
dictionaries independent and retains a copied entry after removal from its
source. Without the negotiated graphical heap, mutable dictionaries admit 16
distinct keys and dictionary snapshots admit 32 entries. With `GHP1`, both
limits are 128. `allKeys` and `allValues` retain their elements independently of
the source dictionary; neither promises a dictionary order. Direct fast
enumeration copies keys into the caller's batch buffer under the read guard.
Mutable dictionaries publish a mutation counter even for replacements that
preserve the count. The [SDK probe](../fixtures/darwin-dictionary/dictionary.m)
checks empty dictionaries, two-slot batches and compiler-generated loops
across 18 distinct keys in both Foundation profiles. The [collection
client](../fixtures/darwin-dictionary/large.m) enumerates 65 keys, builds a
reverse dictionary and checks each snapshot index against its enumeration
after removing the entries and releasing the source. This exercises the
collection operations, not Spectacle's integrated launch.
Lookup 78 resolves `NSMutableURLRequest` at Foundation ordinal 2. Sparkle
constructs URL requests and sets `User-Agent`. The same [SDK client](../fixtures/darwin-url-request/)
on macOS 27.2 and in Space reads the URL, cache policy, fractional timeout
and `GET` method, and replaces and removes a header by case-insensitive name.
Guest requests support 16 distinct headers and absolute ASCII HTTP(S) URLs
up to 1,023 bytes. They neither resolve hosts nor send requests. Asking for
`HTTPBodyStream` stops the guest with exit 127.
Lookup 79 resolves `NSNotificationCenter` at Foundation ordinal 2. The same
[SDK client](../fixtures/darwin-notification-center/) on macOS 27.2 and in Space
receives synchronous callbacks filtered by name and sender, reads the posted
user info, and removes registrations independently on two centers. This guest
provider does not originate application or system events. Each center supports
16 registrations and eight simultaneously live payloads; unregister observers
before invalidating them. Block registration is unsupported.
Lookup 80 resolves `NSNull` at CoreFoundation ordinal 13. The [SDK null
client](../fixtures/darwin-null/) on both macOS 27.2 and Space reads back a
stored null from a dictionary and distinguishes it from a missing key. Both
`+[NSNull null]` and `kCFNull` refer to the same object, distinct from either
Boolean. The guest does not implement secure coding.
Lookup 81 resolves `NSNumber` at Foundation ordinal 2. The [SDK number client](../fixtures/darwin-number/)
on macOS 27.2 and Space reads back a negative `int`, a 64-bit unsigned value
above `INT64_MAX`, and a fractional `double` after copying it. Spectacle's
shortcut validator uses `CFNumberGetValue` with `kCFNumberLongType`. Space
writes an eight-byte `long` and reports whether it represented the boxed value
exactly. Other destination types and number formatting are unsupported.
Lookup 82 resolves CoreFoundation's `NSObject`
to the same class and metaclass used by libobjc, without a second root object.
Lookup 83 resolves Foundation's `NSPipe`. The [SDK pipe client](../fixtures/darwin-pipe-foundation/)
checks two pipes in QEMU with and without AppKit. Each endpoint has its own
Objective-C allocation so the graphical instance table recognizes it as a
message receiver. The pipes deliver distinct binary payloads through
`writeData:`, POSIX `read` and `readDataToEndOfFile`. Each reader reaches EOF
only after the writer closes and the reader drains the queued bytes. Guest libSystem
matches [Darwin's x86-64 pipe ABI](https://github.com/apple-oss-distributions/xnu/blob/main/libsyscall/custom/__pipe.s):
the trap returns two descriptors in registers; user code writes the `int[2]`.
Each activation can own up to four pipes backed by the existing 4 KiB rings.
There is no blocking scheduler or `SIGPIPE` delivery here: an empty live pipe
or full ring returns `EAGAIN`; writing after the last reader closes returns
`EPIPE`. Linked `fcntl` checks pipe
ownership before returning status, changing flags or duplicating an endpoint.
`F_DUPFD` and `F_DUPFD_CLOEXEC` select the lowest free pipe slot (5–12)
at or above the requested minimum. A minimum outside 0–12 returns `EINVAL`;
no qualifying free slot returns `EMFILE`. Only the latter command sets the
copy's close-on-exec flag. The [task client](../fixtures/darwin-task/) releases
the original pipe through `NSTask`, then transfers binary data through the
copies and checks EOF after the final writer closes. Sloth
queries `F_GETOWN` at `0x10000a6bd`. A live pipe has no signal recipient;
a closed descriptor returns `EBADF`. Regular-file `fcntl` is not implemented.

Sloth sends `readDataToEndOfFile` for `lsof` at `0x10000bf18` and for
`file` at `0x10000875e`. Foundation reads from the handle's current offset
and returns a copied `NSData`, including an empty object at EOF. With the
graphical heap (`GHP1`), the client drains and decodes a full 4,096-byte ring.
Console allocations still top out at 3,840 bytes. A close during I/O defers
descriptor reuse until the last operation finishes. A read error (including
`EAGAIN`), allocation failure or an extra byte beyond the limit exits 127
rather than reporting a truncated result. This test has no child process.

At `0x10000bf62` Sloth decodes the helper output with
`initWithData:encoding:`. The [pipe client](../fixtures/darwin-pipe-foundation/)
exercises that sequence in QEMU. Foundation accepts UTF-8, strips an initial
byte order mark and copies the complete input, including embedded NULs. The
string survives the source pool drain and reports its length in UTF-16 units.
Malformed or truncated input and other encodings return `nil`. Sloth itself
still stops before launching `lsof`.

The [isolated helper test](../fixtures/darwin-task/) exercises a private
launch trap below Foundation. The child has one RX image page and one RW/NX
stack page. It reads EOF on stdin, borrows the parent's pipe writer for
stdout and discards stderr. The parent closes its own writer to deliver EOF.
Exit and fault both clear the payload frames before reuse. Execution is
synchronous, without a timeout or concurrent pipe drain.

Lookup 84 resolves Foundation's `NSProcessInfo` at ordinal 2. The [SDK client](../fixtures/darwin-process-info/)
reads the same positive PID through `processIdentifier` and `getpid()` within
each launch, and a different PID on the next launch. The same binary passed
on macOS 27.2. Space's PID identifies only the linked activation, not a kernel
task. Sparkle also probes `operatingSystemVersion` with `instancesRespondToSelector:`;
the guest searches the class hierarchy and returns `NO` for that selector.
Sudden termination remains unsupported rather than acknowledged without effect.

The linked namespace has no waitable child processes. `waitpid` checks the Darwin
option bits, then returns `-1/ECHILD` without touching the status word; the
activation's GCD worker shares its PID. The [CPU query client](../fixtures/darwin-sysctl-cpu/)
reads the activation's single x86 CPU and baseline SSE capabilities through
`sysctlbyname`. No host model, clock frequency or physical RAM size is exposed.

Lookup 85 resolves AppKit's `NSProgressIndicator` at ordinal 1. The original
[SDK client](../fixtures/darwin-progress-indicator/) checked independent indicator
frames and styles on macOS and Space. On Space the extended client also checks
two detached `NSBox` views. Each keeps its own `boxType` across frame changes.
Space accepts the five SDK box types and refuses out-of-range values and
`startAnimation:` on the detached bar. Attached spinners on a focused work
surface use the seat's one-tick wait. Only the main context paints after the
kernel rechecks the loan. `usesThreadedAnimation` records the preference;
Space does not create a drawing thread or animate while the main loop blocks
inside guest code. The startup SDK guest checks changing pixels without
input, stops the spinner on a search edit, opens NSOpenPanel and verifies
that the spinner stays hidden when the parent regains focus.

Signed Sparkle resolves `NSString` at lookup 86 and Foundation's `NSTask` at
lookup 87 (ordinal 2). The [task client](../fixtures/darwin-task/)
checks Sloth's `lsofArguments` sequence in QEMU with plain and XML Foundation.
It copies three arguments, appends `-n` and `-P`, and verifies that subsequent
edits leave all five task arguments intact. Two tasks copy their launch paths and argument
arrays and retain their assigned streams independently. Replacing a stream
releases its prior handle or pipe; the other task can still transfer bytes
through a shared pipe. A fresh task borrows descriptors 0, 1 and 2.

`launch` freezes the configuration and runs one explicitly granted static
helper with null input and error handles and an output pipe. Foundation
closes the pipe writer before returning. In QEMU the SDK client reads
`first` to EOF and observes `terminationStatus` 37 on two launches. The
same bytes packaged as data alone cause exit 127. Default streams, a second
launch of the same task, `waitUntilExit` and working-directory overrides
remain unsupported. No host process runs.

Sloth configures two `fileHandleWithNullDevice` handles for the helper's
standard input and error. The SDK client's Space-only `null` mode exercises
that setup alongside a working pipe. The linked Darwin personality reserves
`/dev` against bundle entries and opens only `/dev/null` in read, write or
read/write mode. Two independent descriptors per activation return EOF on
read and discard writes after checking guest memory. A third open fails with
`EMFILE`. Closing one handle leaves the other and any pipe endpoints intact.
The optional [guest lsof subset](../services/darwin-lsof.asm) runs in the
child domain with a [separate metadata grant](../sci-schema.md#mac-helper-execution).
It accepts `-F fpPcntuaTdDiR +c0` with optional `-n` and `-P`. The SDK
parent verifies its own PID, command, guest UID, text path, open scratch
file and two null handles through the pipe. It cannot enumerate other
processes, pipes, sockets or host files. The text record describes the
parent's loaded executable, not a descriptor opened by the child.

Lookup 88 resolves `NSThread` at Foundation ordinal 2. On main, the
[SDK thread client](../fixtures/darwin-thread/)
gets the same object from `mainThread` and `currentThread`. Two unstarted
threads each have a separate mutable dictionary and report `NO` for
`isMainThread`. The same executable passed on macOS. Space refuses
`detachNewThreadSelector:toTarget:withObject:` before returning or invoking
the target; a second launch starts with fresh thread state. A separate provider
test verifies distinct main and worker identities and dictionaries when both
contexts ask for main simultaneously. It does not run Foundation on a Space worker.

Lookup 89 resolves `NSTimer` at CoreFoundation ordinal 13 to Foundation's
guest implementation. The [SDK timer client](../fixtures/darwin-timer/) runs
unchanged on macOS and Space: an explicit `fire` calls the guest target with
the timer, a one-shot timer invalidates after the callback, and a repeating
timer can invalidate itself. Firing an invalid timer does nothing. These are
unscheduled timers. Sparkle references the scheduled factory, which Space
refuses; no run loop delivers timed callbacks yet. The class and metaclass
binds require libobjc's checked method-signature lookup. Existing Foundation
exports keep their addresses; the `NSFormatter`, `NSByteCountFormatter`, and
`NSDictionary` metaclass names use the extra directory (`FEX3` in current
images, `FEX2` in older plain images).

Signed Sparkle resolves `NSURL` (lookup 90), `NSURLDownload` (91),
`NSURLRequest` (92), and `NSUserDefaults` (93, CoreFoundation ordinal 13).
`NSUserDefaultsController` resolves at lookup 94 (AppKit ordinal 1). Its
shared controller has one values accessor: `valueForKey:` and `setValue:forKey:`
send messages to the standard defaults object rather than maintaining a second
store. The [SDK client](../fixtures/darwin-defaults-controller/) checks immediate
writes in both directions and a fresh store after relaunch. Signed Sparkle
registers for changes to two `values.<key>` paths with options zero. For up to
16 main-context registrations, AppKit copies the ASCII path and holds a
weak observer token. The activation-local CFPreferences store calls its PCH1
listener after unlocking when a current-application write changes the stored
object identity. The listener sends the original context, controller, path and
an immutable setting-change dictionary to matching live observers. Observers
requesting `NSKeyValueObservingOptionNew` also receive the committed value
under `new`, or `NSNull` for removal, captured before callback dispatch. Removing a
registration disconnects that observation; the last removal detaches the hook.
Deferred edits, nested paths, other KVO options, worker writes to an observed
domain, and cross-process preferences notifications are not implemented. The
SDK client retains its refusal control for an observer without a callback.

Signed Sparkle resolves `NSValue` at lookup 95 (Foundation ordinal 2).
Its updater dictionary uses `valueWithNonretainedObject:`. The [SDK client](../fixtures/darwin-value/)
retrieves, replaces and removes entries using separate boxes of the same
object on Space and macOS 27.2. Neither the box nor the dictionary retains
the referent. Boxes use the activation's existing 64-slot pool; Space does
not implement autorelease pools or arbitrary `valueWithBytes:objCType:`.
The [programmatic view controller](../fixtures/darwin-window-controller/view-controller.m)
loads a view on first access and runs `viewDidLoad` after the subclass sets
the view. `isViewLoaded` does not trigger loading. Controllers retain their
views independently and release them on replacement or final release. The
default nib loader remains unavailable. These views have no window or seat.

Lookup 96 resolves `NSWindowController` at AppKit ordinal 1. The
[window-controller SDK client](../fixtures/darwin-window-controller/) makes
the same `initWithWindowNibName:owner:` super call as Sparkle. Named controllers
report their own nib name and owner without loading the nib. Controllers use
NSObject's reference count. Final release calls the subclass's `dealloc`;
AppKit releases the copied nib name and leaves the unowned owner alone. This
does not admit AppKit on dispatch workers. With no nib and
a nil window, `isWindowLoaded` is true on both Space and macOS 27.2. Space
refuses a request to load a nib rather than inventing a window. It cannot
attach the controller to a live `NSWindow` either.

Lookup 97 resolves `NSWorkspace` at AppKit ordinal 1. Sparkle's
`sharedWorkspace` and `notificationCenter` selectors use a guest workspace
with its own Foundation notification center, distinct from the default
center. Both live within one activation. If constructing the center calls
back into `notificationCenter`, all callers get the first published center,
including observers registered during construction. AppKit releases the
unused center without holding the object allocator lock. This does not
change which framework combinations can start a worker. The [SDK client](../fixtures/darwin-workspace/)
receives one callback when it posts to the workspace center, none from the
default center, and none after removing the observer, on Space and macOS
27.2. No host events are relayed. Workspace `openURL:` is refused before
returning; this does not grant permission to launch another application.

With the optional XML parser packaged, lookups 98 and 99 resolve Foundation's
`NSXMLDocument` and `NSXMLElement` at ordinal 2. Sparkle's category targets the
same element class returned by document queries and `objc_getClass`. Lookup 100
binds WebKit's `WebView`; lookup 101 binds the exception type descriptor
`_OBJC_EHTYPE_$_NSException` from CoreFoundation (ordinal 13). The
[SDK client](../fixtures/darwin-exception/) calls the descriptor's matcher on
Space and macOS 27.2: both accept an NSException subclass and reject an
unrelated NSObject. This does not execute an `@catch` handler or unwind a stack.
Lookups 102 and 103 resolve the `NSObject` and `NSWindowController` metaclasses.
Lookup 104 resolves `_SecCodeCopyDesignatedRequirement` from Security (ordinal 7).
Lookup 105 resolves `_SecCodeCopySigningInformation`. With default flags the
same SDK client on Space and macOS 27.2 reads `com.divisiblebyzero.Spectacle`
and `org.sparkle-project.Sparkle` from the two release files. The unsigned
control returns its executable URL without an identifier. Foundation owns the
dictionary: CoreFoundation lookup, retain and release use that same object.
For `kSecCodeInfoUnique`, both systems return the SHA-256 alternate CodeDirectory's
20-byte fingerprint: `9d93c7a077771fa8052e69965a9cf8d71b527ccd` for Spectacle
and `90da2bd2fbe0fd2ada22d7584a643941d046669d` for Sparkle. Neither uses the
weaker primary SHA-1 fingerprint. This is metadata: changing a signed byte in
the `TestCode` fixture left its fingerprint unchanged on both systems, while
macOS `codesign --verify` rejected the changed file. Space does not verify trust,
import certificates or return Sparkle's extended logging fields (flags `0x1e`).
Lookup 106 resolves `_SecDigestTransformCreate`. Lookup 107 resolves
`_SecItemImport`, called by `-[SUDSAVerifier initWithPublicKeyData:]`. On
Space and macOS 27.2 the same [SDK client](../fixtures/darwin-security/)
imports Spectacle's 1,178-byte PEM public key into a one-element CFArray,
retains the key past array release and exports its 830-byte DER encoding.
The bytes match OpenSSL; the DSA block size is 256 bytes. This imports
public key material in memory, not into a keychain, and does not verify an update.
Lookup 108 resolves `_SecRequirementCopyString`. The SDK client released each
requirement before comparing the returned text with macOS `codesign -d -r-`.
On Space and macOS it matched all 310 bytes for Spectacle and 308 for Sparkle,
including the parentheses around the alternative certificate clauses. Changing
one character in the expected certificate OU made the comparison fail on both.
Lookup 109 resolves `_SecStaticCodeCheckValidityWithErrors`. For thin files
Space compares the signed pages with the selected CodeDirectory. On Space and
macOS, changing the last byte of `TestCode`'s partial fourth page returns
`errSecCSSignatureFailed`; the unsigned control returns `errSecCSUnsigned`.
Both return an OSStatus-domain CFError on request. Intact pages alone do not
establish trust: Space returns `errSecCSUnimplemented`, including for the two
unchanged Spectacle release files. Bundle seals, CMS and requirement evaluation
remain unsupported. Lookup 110 resolves `_SecStaticCodeCreateWithPath`.
Lookups 111–114 resolve the Security group, read transform, connection and
execution functions. On Space and macOS 27.2 an SDK client connects a file
stream to a SHA-1 digest, releases the two transform references, and executes
the group. It returns the same 20 bytes for the unmodified Spectacle executable
and for the Sparkle dylib as `shasum` on each file. This is the first edge of
Sparkle's update pipeline. Lookup 115 now resolves `_SecVerifyTransformCreate`.
An [SDK client](../fixtures/darwin-security/verify-group.md) connects that digest
to a DSA verifier. The verifier's default plaintext mode hashes the 20 bytes again.
Space and macOS 27.2 return true for a signed test archive and false for changed
content, a single-hash signature or a different public key. The group retains
all three transforms; the verifier retains its key and signature. The arithmetic
runs in guest memory without adding a kernel service, mapping or grant.

For Spectacle 1.2 build 672, macOS streamed the original 2,833,274-byte ZIP.
It exceeds Space's 2 MiB bundle-record limit. A Space client supplied its
20-byte SHA-1 as plaintext to the verifier with the release public key and
[historical appcast signature](https://github.com/eczarny/spectacle/blob/50a0410b7669dc1380faf30a4d798ee7004819d5/updates/appcast.xml).
Space returned true and returned false after changing one digest byte. This
checks a detached signature, not code trust or permission to install an update.
With verified release packaging, Sparkle binds lookup 119, `__DefaultRuneLocale`
from libSystem (ordinal 11), to the immutable C locale object. The same
[macOS 10.12 SDK client](../fixtures/darwin-rune-locale/) on Space and macOS 27.2
reads all 256 byte classifications and both case maps and prints `1a41125f2148b652`.
It does not require a locale service, syscall or mutable process locale.
Lookups 120 and 121 bind the global and stack block classes. With the optional
guest libunwind, lookup 122 (`__Unwind_Resume`, libSystem ordinal 11) resolves.
With the Objective-C language runtime in `UNW2`, Sparkle binds lookup 127,
`___objc_personality_v0`, from libobjc (ordinal 10). Lookups 128 and 129 bind
`___sprintf_chk` and `___stack_chk_fail` from libSystem (ordinal 11).
Sparkle calls the former with `%02x` and unknown object size to print each
digest byte. The [SDK client](../fixtures/darwin-sprintf-check/) checks the
result, return count and surrounding bytes. In QEMU it also exercises
`___snprintf_chk`: a zero-sized destination measures the full output, a short
one receives a terminated prefix, and a request exceeding the object size
ends only the guest, even when the text would fit. The guest
implements `%%`, 32-bit `d/i/u/o/x/X`, `%zu`, byte `%c`, `%s`, and `%.*s`.
It accepts decimal field widths and zero padding for integers;
other conversions terminate the activation, as does overflow of a known
object size, including the terminator. This runs entirely in the existing
guest libSystem pages. Sparkle binds `___stack_chk_guard` at lookup 130
to the activation's read-only guard. Lookup 131 binds `___stderrp` to the
activation's writable standard-error pointer. Sparkle loads that pointer for
`fwrite` and `fputc` in its update diagnostics. Sparkle binds `__dispatch_main_q`
at lookup 132. Lookup 133 binds `__dyld_register_func_for_add_image` from
libSystem. The guest calls each newly registered function synchronously with
the executable's Mach header and slide, then the bundled dylib's if present.
These are the same headers the unwinder sees. Space's flat providers are not
Mach-O images. No images load after entry, so no callback list or new loader
service is needed. The [SDK clients](../fixtures/darwin-add-image/) checked
both registrations and both slides on Space and macOS.

Sparkle also imports `_fprintf` for version numbers, paths and octal file
modes. Guest libSystem uses the same format subset as `___sprintf_chk` and
writes through the existing stream. The [stderr client](../fixtures/darwin-stderr/)
checks the bytes, return counts and `EBADF` for a read-only stream in Space.
Spectacle's loader stops before this import; its updater has not run.

Sparkle binds `_asprintf` at lookup 136. Its two call sites build names with
`_Tt%cSs%zu%.*s%s` and `%.*s.%.*s`. Guest libSystem shares one formatter
with `___sprintf_chk`, measures the output, and allocates the terminated
result on the caller's existing heap. The same [SDK client](../fixtures/darwin-asprintf/)
on macOS and Space checks both names and frees the results independently.
When the guest heap cannot fit the string, `asprintf` returns `-1`, sets
`ENOMEM`, and clears the result pointer. Sparkle binds `_chmod` at lookup
139 (libSystem ordinal 11). Its file-attribute code selects `lchmod` for a
symbolic link and `chmod` otherwise. Sparkle binds `_class_addMethod` at
lookup 140. Its arclite code uses this function for subscripting methods.
Lookups 141 and 142 resolve `_class_addProperty` and `_class_addProtocol`.
The verified framework also resolves the class reflection and replacement
imports at 143–151. At lookup 154 it requests libSystem's
`_dispatch_get_global_queue`. Space admits a worker for libSystem alone or
with a worker-capable libobjc. The [SDK client](../fixtures/darwin-block-object/worker.m)
releases its last main-thread reference after submitting a captured object.
The worker calls the object's method and deallocates it; main receives `42`.
The same Mach-O passed on macOS and in Space. Sparkle also selects Foundation
and other providers outside this two-library contract.
The verified framework still refuses this import before guest entry.
Without verified packaging the guest refuses the framework.

In both Foundation variants `+[NSOperationQueue mainQueue]` returns a single immutable
queue object. `addOperationWithBlock:` submits to the activation's existing
libSystem main queue. The [SDK client](../fixtures/darwin-dispatch-main/operations.m)
checks deferred execution, ordering with direct dispatch, nested submissions
and cleanup across launches. Private queues and `NSOperation` objects are
unsupported. Only plain Foundation exports the separate metaclass symbol.

Sparkle passes the main queue to `dispatch_async`. Guest libSystem copies
each submitted Block and runs it in submission order when a client enters
`dispatch_main`. The same [SDK client](../fixtures/darwin-dispatch-main/)
on Space and macOS captures two distinct values from a reused stack frame;
a submission from the first callback runs after the second callback. An exit
with pending work leaves nothing to run in the next launch. This single-thread
subset holds eight pending Blocks. Overflow, unsupported queues, unsupported
Block ownership helpers, and waiting for work on an empty queue terminate the
activation when no worker has started. There is no worker pool or AppKit event-loop integration.

Sparkle creates an anonymous serial queue for logging. The [serial client](../fixtures/darwin-dispatch-main/serial.c)
uses `dispatch_once_f` to create one and runs synchronous Blocks on the
caller's guest stack. Submissions take tickets in order. Recursing into the
same queue terminates that activation instead of hanging. Private queues do
not support async work, and `dispatch_sync` does not target the main or global
queue. Creating a serial queue never authorizes a worker.

The default (0) and high (2) global queues share eight pending slots and one
second CPL3 stack in the same domain. Other priorities or nonzero flags return
null. Pending high jobs run before pending defaults, FIFO within each class;
they never interrupt a running callback. The [SDK test](../fixtures/darwin-dispatch-worker/)
holds the worker while main submits D1, H1, D2, H2 and checks H1, H2, D1, D2.
ARC recognizes the selected libSystem's main and global queues as immortal
identities for retain, release and autorelease only. This grants no message
dispatch. The worker runs with libSystem alone or with worker-capable libobjc.
The latter can also select the worker-capable Objective-C unwinder. A compiled
[SDK client](../fixtures/darwin-objc-catch/worker.m) catches different objects
on both stacks and rethrows on main while the worker's catch is still active.
The worker can also use CoreGraphics value queries with a marked provider;
these read no display state and grant no compositor access.
A [checksum client](../fixtures/darwin-commoncrypto/dispatch-checksums.c)
uses marked libz and CommonCrypto providers to compute CRC-32, Adler-32 and
SHA-1 on the worker while main advances a separate SHA-1 digest.
A [queue client](../fixtures/darwin-iokit/worker-queue.c) publishes two messages
on main and consumes them with IOKit on the worker. The queue resides entirely
in guest memory. The worker gets no device mapping or notification port.
A [CoreServices client](../fixtures/darwin-fsref/worker-fsref.c) keeps a
directory reference on main while its worker resolves a selected file and
checks its catalog flags. An omitted file still returns `fnfErr` on the worker.
IRQ0 can switch contexts while main is in ordinary guest code. An idle worker parks, and a
pending wake survives a submission racing with park. Each context has its
own errno and floating-point state. The [SDK worker client](../fixtures/darwin-dispatch-worker/)
waits without making a syscall, receives the result on its original main
stack, and exits. No new Space capability or global input access is granted.

Plain Foundation also runs on that worker when its only mapped libraries
are libSystem, libobjc and Foundation. The [SDK client](../fixtures/darwin-foundation-worker/)
posts a notification from main and another from the worker. Both callbacks
must enter before either returns. They check their `NSThread` identities and
the same captured main bundle's path. The [XML SDK client](../fixtures/darwin-foundation-worker/xml-worker.m)
adds the worker-capable Expat parser to that graph and uses the XML build of
Foundation. Main and worker each parse a different string, hold both documents
live and read distinct element names. Malformed input returns `NSError`. The
string initializer accepts up to 4096 bytes of declaration-free UTF-8 XML;
the file initializer still lets the parser detect the file's encoding.
The [defaults worker](../fixtures/darwin-user-defaults/return-worker.m) adds
CoreFoundation to the XML graph. Main and worker each get a defaults value;
removing both entries and draining main's pool frees only main's value. The
worker drains its own pool, reuses the slots, and reads an XML element from
a packaged file URL. Omitting the resource denies that read. XML Foundation
also admits libz and CommonCrypto when each mapped checksum provider carries
its `SUM1` worker header. An [SDK guest](../fixtures/darwin-foundation-worker/)
holds two partial hashes live and checks CRC32, Adler32 and SHA-1 for the two
element names returned by XPath. The plain Foundation graph remains unchanged.

With the `BZR1` bzip2 provider, an [SDK guest](../fixtures/darwin-bzip2/README.md#compressed-xml-on-a-foundation-worker)
holds two compressed input streams open on main and a worker. Each parses its
own decoded XML and checks a different XPath result. An older bzip2 provider
still refuses the worker before entry. This supplies no updater or UI service.

With `XAR1`, main and the worker each hold an open archive, read a scalar
subdocument property containing XML, and query it after closing the archive.
Passing the same archive twice fails the XPath check. A corrupt table of
contents fails at open; an unmarked XAR provider refuses the worker before entry.

With Carbon and CoreServices, main and the XML worker exchange the name of
their XPath result and the kind of their selected `FSRef` in two private
Carbon events. The worker distinguishes a packaged file from a directory
and a missing path. Neither context receives a system event or a hotkey.

On main, a [Carbon SDK client](../fixtures/darwin-carbon-event/target.c) installs
application and dispatcher handlers and sends its own events synchronously. It
checks nested delivery, removal during dispatch and callback status. A worker
cannot install handlers or dispatch to either target. This does not register a
global shortcut or give Spectacle a window.

Carbon also binds the two [global hotkey imports](../fixtures/darwin-carbon-event/README.md#global-shortcut-registration).
A focused seat loan is not a global input grant. Valid `RegisterEventHotKey`
requests return `kEACCESErr` and a null token with or without a loan;
`UnregisterEventHotKey` rejects references because none was issued.

With `SCW1` Security and worker-capable CoreFoundation, [another SDK guest](../fixtures/darwin-security/)
shares a SHA-1 transform between main and the worker. Only one execution
returns a digest; neither context obtains admin rights or a privileged pipe.
All 64 CF slots remain available after both release their objects.

The [XML geometry client](../fixtures/darwin-foundation-worker/xml-worker.m)
uses the two XPath results to build different rectangles. Main and the worker
each read the other's `AXValue`, intersect it through ApplicationServices'
CoreGraphics re-export, then release it. Neither context is trusted to control
another application. Removing either provider's worker tag refuses the launch.

A [bundled framework](../fixtures/darwin-bundle-import/) can submit the work
and queue a completion on main under the same rule. AppKit and WebKit with
the `MUI1` marker can coexist with an XML worker. Their code pages remain
readable for Objective-C metadata, but the CPU disables execution on those
pages while the worker runs. The single-CPU scheduler restores execute access
on return to main or after a worker fault. This does not isolate writable data
between threads or grant either thread access to a surface.
The [WebView client](../fixtures/darwin-webview/xml-worker.m) transfers an XPath
result to main and reads back its view state. Calling a WebKit getter or an
AppKit getter on either its header or body page from the worker faults the
activation. Removing either `MUI1` marker refuses the queue import before entry.

Direct class and metaclass imports of `NSWorkspace`, `NSRunningApplication`
and `NSImage` require matching `PID4` tags after the AppKit and Foundation string directories
(file offsets `0x19b8` and `0x1620`). Foundation checks the workspace receiver
against the class address following AppKit's tag. With libobjc launch slots
and `NSNotificationCenter` available, the worker can acquire, retain and release
the same workspace as main. The WebView client checks worker-first publication.
The workspace's `notificationCenter` getter and UI methods still run in AppKit on main.

Foundation validates the `iconForFile:` receiver and calls the selected
CoreFoundation `WKSP0001` table referenced at body offset zero. AppKit uses the same
decoder on main. Absent or incompatible CoreFoundation yields nil. Neither
query makes AppKit executable on the worker. `NSImage` inherits libobjc's
reference counting; its Foundation deallocator releases the TIFF before
calling the superclass. The WebView worker retains a selected icon across
pool drain. Main checks all 256 pixels and releases it on both launches.
Selecting only the other icon returns nil.

`NSWorkspace` queries `typeOfFile:error:` and `type:conformsToType:` use
the same worker-safe table. Only read-only guest package entries qualify.
The exact parent of the selected `Contents/MacOS` executable has type
`com.apple.application-bundle`, conforming to application and bundle.
Other directories return `public.folder` and files return `public.data`.
This is a bounded hierarchy, not a system type registry. A missing path
returns nil and Cocoa error 260. `+[NSBundle bundleWithPath:]` returns
the canonical main bundle only for that selected application directory.
The SDK worker checks that `Contents` and a missing sibling cannot resolve
to the main bundle and that an application does not conform to `public.image`.

`NSRunningApplication` also requires `_getpid`. AppKit supplies the immutable singleton. Foundation
implements current application, local PID lookup, ownership, process ID and
bundle URL. A different or invalid PID returns nil. The URL uses the main
executable's packaged `Contents/MacOS` path; standalone executables have no
bundle URL. Neither operation observes host processes or changes seat focus.
The WebView worker checks identity across contexts and refuses unrelated PIDs.
The [workspace client](../fixtures/darwin-workspace/frontmost.m) checks both
URL cases and loss of frontmost status when the surface is destroyed.

In signed Spectacle 1.2 build 672, Sparkle now binds `_dispatch_get_global_queue`
at its libSystem ordinal. Its CoreFoundation imports include the default allocator,
bundle identifier, name and version keys, and the framework version number. Both
release images link against CoreFoundation 1348.28 and compare the number to
1212 in their ARC compatibility code. Space reports the 10.12 SDK profile's
1348.28; this does not imply full framework coverage. The [SDK client](../fixtures/darwin-preferences/)
reads all three key strings, changes the version double, and sees the original on
relaunch. Sparkle's CoreServices imports for `kUTTypeApplication` and
`kUTTypeBundle` bind to immutable strings. The [SDK client](../fixtures/darwin-uti/)
checks their contents and ownership on main and a worker.

Sparkle also binds `mmap` and `munmap` from libSystem. For a readable bundle
or scratch descriptor, the linked personality implements `PROT_READ` with
`MAP_PRIVATE` as a launch-private snapshot. The file position does not move.
Space maps zero-filled frames read-only and non-executable, copies no bytes
past EOF, and accepts page-aligned partial unmaps. The 2 MiB window does not
support shared, writable, fixed-address or anonymous mappings, or whole pages
beyond EOF. Closing the descriptor leaves the mapping live; unmapping or exit
returns the frames. An [SDK guest](../fixtures/darwin-file-map/) reads across a
page boundary, then in separate launches faults on write and after unmap.
The signed framework resolves `_objc_allocateClassPair`, `_objc_constructInstance`
and `_objc_copyClassNamesForImage` at its libobjc ordinal. It also binds
`_objc_destroyWeak`, `_objc_getProperty` and `_objc_initializeClassPair`.
The loader accepts the absent weak `_objc_readClassPair` at preflight and
continues through `_objc_retainBlock`, `_object_getIndexedIvars`, `_object_getIvar`
and `_object_setIvar`. Sparkle also resolves `_open`, `_perror`,
`_protocol_getMethodDescription`, `_protocol_getName` and both mutex calls.
Its `_statfs$INODE64` query reads the selected bundle's read-only mount flag.
The [SDK volume client](../fixtures/darwin-statfs/statfs.c) checks sealed byte
counts and writable scratch capacity, including an unlinked file held open.
Space completes the signed framework's binds before starting Spectacle's own
import checks. Framework binding alone executes no application code.

Sparkle's weak lazy import of `property_copyAttributeList` resolves to guest
libobjc. The [SDK client](../fixtures/darwin-property-attributes/) reads flags,
quoted names and values in declaration order. Each copy is one allocation
the caller can release with `free`; editing it does not change the property.

`protocol_getMethodDescription` reads the requested required/optional and
instance/class list on the registered protocol, then searches its parents in
declaration order, depth-first. The [SDK client](../fixtures/darwin-protocol-description/)
checks selector identity, exact type encodings and the empty pair for a miss.

`perror`, `warn` and `warnx` write through guest libSystem's existing stderr
stream. The [SDK client](../fixtures/darwin-diagnostics/) checks the C-locale
messages for all 107 Sierra errno values, formatted prefixes and the new
program name on relaunch. No host logging service or new grant is involved.

The [macOS SDK file-times client](../fixtures/darwin-file-times/) compares
`stat(path)` and `fstat(fd)` for sealed resources and private scratch files.
Both use the same 144-byte INODE64 record without opening another descriptor.
Implicit directories return `ENOTSUP`. After unlink, the old path returns
`ENOENT` without writing the record, while open descriptors retain the old
file's timestamps even if the name is reused. `futimes(fd, NULL)`
samples Space's wall clock once for both fields; an invalid timeval pair leaves
both unchanged. Sealed resources allow read-only `O_SYMLINK` opens on regular
files, but reject timestamp changes with `EROFS`. Neither namespace has symlinks.
`readlink` uses the existing path lookup: an existing file or directory gives
`EINVAL`, while lookup errors propagate without writing to the caller's buffer.
Packaging a host symlink as a selected file does not create a guest symlink.

Sparkle queries `com.apple.quarantine` with `getxattr`. The immutable package
record has no extended-attribute metadata: a query returns `ENOTSUP`, and
removal returns `EROFS`. Only a newly created scratch file is known to have
no attributes (`ENOATTR`). The [xattr client](../fixtures/darwin-xattr/)
checks size probes, reads, removal, bad names, and paths outside the package.

Spectacle's executable also calls `dispatch_once`. The provider runs the
block synchronously, then writes the SDK's completed token (`~0L`). Nested
initialization of another token works; recursion on the same token refuses
the activation instead of waiting on its only thread.

Both release images import `___objc_personality_v0` and carry compact unwind
tables; Sparkle also carries DWARF frame records. LibSystem now supplies the
dyld query used to find those tables, `_dyld_find_unwind_sections`. It reads
the mapped Mach-O headers in guest memory. On Space and macOS the same
[SDK client](../fixtures/darwin-unwind-sections/) finds both tables for its
own PC, only compact unwind for its relocated framework, and no image for a
stack address. A separate [SDK client](../fixtures/darwin-unwind-resume/) raises
a foreign exception through two compiler-generated frames. The same x86_64
binary prints `sSiChbKe` and exits 0 on Space and macOS 27.2: search selects
the outer catch, the inner cleanup runs once, and `_Unwind_Resume` delivers
the original exception to that catch. Space uses standalone LLVM libunwind
18.1.8 in the guest; the client supplies its own personality and catch hooks.
That client tests the unwinder, not language-level type matching.

An [Objective-C SDK client](../fixtures/darwin-objc-catch/) instead uses the
system throw, personality, begin/end catch and rethrow imports. On Space and
macOS 27.2 it prints `1F2IBSZ` and exits 0. A second exception is thrown and
caught by `id` during the first exception's `@finally`; the rethrow then skips
a sibling class and delivers the original object to its superclass catch.
The thrown objects stay retained while needed and both balances return to zero.
The guest language runtime uses the existing Objective-C type matcher and
does not implement C++ interoperability or change Foundation's raise methods.

On Space and macOS 27.2, the same [SDK client](../fixtures/darwin-security/)
read Spectacle's executable and Sparkle's dylib as separate files. It copied
their explicit designated requirements (204 and 200 bytes) after releasing
the static-code objects. Both matched the binary requirements compiled by
Apple's `csreq` from `codesign -d -r-` output. The unsigned control returned
`errSecCSUnsigned`; an omitted file produced no static-code reference.
This reads metadata through granted file handles. It does not validate code,
recognize bundle directories or run the updater.

The [SDK XML client](../fixtures/darwin-xml-document/) exercises the messages
Sparkle uses: `initWithContentsOfURL:options:error:` with external entity
loading disabled, then `nodesForXPath:error:` for `/rss/channel/item`. On
Space and macOS 27.2, the same executable reads `Feed #1.xml`, selects two
unqualified items (not the namespaced item or the archive's item), and reads
a node name after releasing the document. No match yields an empty array.
On Space, an omitted file, malformed XML, a DTD, an HTTP URL or an invalid
query yields nil and an error. Space rejects all DTDs, including internal
ones, rather than attempting to resolve entities.

Sparkle sends `objectEnumerator` to that query's result and `nextObject` to
the returned cursor. The [array client](../fixtures/darwin-array-arguments/)
exercises those selectors independently of XML: two interleaved cursors
preserve order and duplicates, and exhausted and empty cursors keep returning
nil on Space and macOS 27.2. The guest enumerator uses Foundation's existing
immutable array copy; it needs no kernel support. A compiled `for … in` loop
on that cursor continues from the same position as `nextObject`; two-slot
batches preserve the same order. An explicit mutation report terminates the
Space guest. This does not add fast enumeration to mutable arrays or XML nodes.

An enumerator over a Space mutable array snapshots the source before exposing
the cursor. An element's `retain` can read the source, but cannot remove a
slot still being copied. Single-item and batch reads claim disjoint ranges
of the immutable copy. This does not grant Foundation access to a worker.

Foundation reads the file through guest libSystem. Its [XML backend](../services/darwin-xml/parse.c)
receives at most 4,096 bytes, stores at most 64 element names and parent
indices, and shares Expat source and allocator code (not mutable state) with
XAR. Queries support absolute child steps with unqualified ASCII names and
at most 16 results. XML2 also preserves up to 64 attributes (16 per element;
2,048 UTF-8 bytes for all qualified names and decoded values). The SDK client
distinguishes `id` from `meta:id`, reads `A&amp;B` as `A&B`, and retains the
attribute array across document release on Space and macOS. Attributes use
concrete `NSXMLNode` objects. The attribute accessors check the receiver
class before reading the words that documents and elements reuse. Namespace
declarations are not attributes. These immutable nodes do not implement
children, text, arbitrary XPath or fast enumeration. Sparkle's full
`attributesAsDictionary` category has not run; XML parsing grants no download
authority.

The [NSURLDownload SDK client](../fixtures/darwin-download/) gets the same
answers on macOS 27.2 and Space for ten encoding MIME types: MacBinary and
BinHex match without regard to ASCII case; gzip, ZIP and parameterized or
`x-` spellings in the test do not. This is a format query, not a transfer.
On macOS, `initWithRequest:delegate:` returns a download object; file URL
callbacks arrive when the run loop runs. Space refuses the initializer before
returning or invoking the delegate. No network or destination-file authority
is implied by binding the class.

Sparkle's download completion code passes `downloadFilename` to
`+[NSURL fileURLWithPath:]` and passes that URL to its XML parser. The
[file URL client](../fixtures/darwin-file-url/) tests the conversion, not the
transfer or parsing. An absolute ASCII filename containing ` #%?` keeps those
bytes in `path` and `CFURLGetFileSystemRepresentation`; `absoluteString`
escapes them as `%20%23%25%3F`. The plain factory recognizes `/tmp` as a
directory in the guest namespace; `isDirectory:` supplies the flag without a
lookup. A URL for a missing file does not create it. HTTP and file URL objects
use the same guest pool and retain/release path. The encoded URL is bounded to
1,023 bytes. Relative paths stop the guest rather than inventing a working
directory. No network or filesystem grant changes.

Sparkle's task setup constructs six arguments with `+[NSArray arrayWithObjects:count:]`.
Space now implements that constructor and `-arrayByAddingObject:` without a
process-specific argument container. The [SDK client](../fixtures/darwin-array-arguments/)
passed on macOS and Space: clearing the input buffer does not clear the array,
duplicate objects keep their positions, and appending to a mutable source yields
an independent result. Space permits up to 32 elements and refuses a 33rd at
construction or append. Building arguments does not start a helper or grant
access to its path.

The [CommonCrypto SDK client](../fixtures/darwin-commoncrypto/README.md)
interleaves two caller-owned digest contexts and checks the digest bytes,
including empty input and multi-block padding. It needs only libSystem and
CommonCrypto. Removing CommonCrypto or attributing `CC_SHA1_Init` to libobjc
refuses launch. This is legacy checksum compatibility, not code verification.

A separate SDK client exercises the four authorization calls in guest user
mode. It can create independent references, query an empty rights set and free
each reference. Requests for admin rights and privileged execution are denied
without returning rights or a pipe. Resolving Sparkle's updater imports does
not grant update privileges.

With Inauguration `d4a70d23`, this build's export names end at file offset
`0xf8cee` (exclusive), 29,458 bytes before the fixed writable boundary.
The executable and dylib share the section-validation walk; the fixed-image
Mach-O self-test runs the same 22 scenarios with a table instead of unrolled
calls.

The [SDK WebView client](../fixtures/darwin-webview/README.md) constructs two
legacy WebViews with nil frame and group names. Each inherits NSView geometry
and holds its own non-retaining frame-load and policy delegates, as used by
Sparkle's release notes. `mainFrame` is refused; there is no document loader,
renderer, callback dispatch or browser session. Sparkle's x86_64 bind
tables name no SystemConfiguration symbols. The loader validates the required
library but omits the `SCK1` page when neither image imports it. This revision
has no classes or initializer. A [separate SDK client](../fixtures/darwin-systemconfiguration/README.md)
creates four dynamic-store key names, retains and reads them and the two
domain prefixes as NSStrings, and exits successfully on two launches. These
are names only; they do not query the computer, console user or network.
Sparkle also declares IOKit without binding any of its symbols. Space checks
that the provider exists, then omits the initialization-free, three-export
`IOQ1` page if neither executable nor framework imports it. An app that uses
the queue functions still maps it. This does not change worker admission.
Sparkle loads `/usr/lib/libz.1.dylib` but its
x86_64 bind tables name no zlib symbols. A [separate SDK client](../fixtures/darwin-zlib/README.md)
calls the real `zlibVersion`, `crc32` and `adler32` exports, checking both
one-shot and incremental results. No Sparkle code has run. Guest libxar
exports its four subdocument readers and `xar_extract_tofile`.
Supporting the framework's Objective-C section shapes does not verify its
code signature or supply its remaining imported symbols.
In a separate SDK client on Space, all 20 explicitly packaged scripts under
`Window Position Calculations` opened by their original names (including the
space); their hashes matched the release files. That test supplies the names:
it does not discover them through `NSBundle` or execute their JavaScript.
A separate macOS 10.12 SDK client linked with [MicroQuickJS at 7dbcb77](https://github.com/bellard/mquickjs/tree/7dbcb772e3370951dda120de9ce38a749b5ca6eb)
ran **inside Space** with `-fstack-protector-strong`. It opened all 20 unchanged
scripts by supplied names, evaluated them in one context, and registered 16
callable actions with a JavaScript callback. Two launches called the center
action on two different rectangles; each returned `(180,120,101,83)` and
`(-640,87,319,221)`, matching the host reference, then exited 0. The client
did not use `NSBundle` discovery, `JSContext` or `JSValue` Objective-C methods.
It was not Spectacle's executable, and it did not move a Space window.

With record 32 selected, a client importing the public JavaScriptCore C API
repeated that experiment **without linking the engine into the executable**.
On each of two launches it read all 20 unchanged files, verified 16 callable
actions and obtained the same two rectangles through the separately mapped
interpreter. The script paths and JavaScript registration callback were still
supplied by the client, not discovered or installed by Spectacle.

A second guest passed rectangle fields from JavaScript into compiler-emitted
global C Blocks which call the real guest CoreGraphics imports. On two runs,
Spectacle's unchanged left-half action cycled a 901-point screen through
widths 450 → 600 → 300 → 450. Malformed callback arguments raised JavaScript
exceptions and a throwing property getter retained its exception identity.
The probe supplied the callbacks directly, not through `JSContext` keyed
subscripting. Spectacle's exception handler captures another Block, so simply
returning a stack Block's address from `_Block_copy` would leave a dangling
callback. A separate [SDK client](../fixtures/darwin-blocks/README.md) copies
scalar and nested Block captures, overwrites the creating stack frames and
calls the surviving copies. libSystem runs the compiler's copy/dispose helpers
for Block fields and reclaims the copies after the last release. Global Blocks
still need no allocation. For a strong Objective-C capture, libSystem uses the
selected libobjc's `objc_storeStrong` to acquire one reference on first copy
and release it on last disposal. The [SDK object client](../fixtures/darwin-block-object/)
observes the same retain, invocation and deallocation on macOS and Space for
both a direct and a nested capture. `__block` byref and weak captures still
terminate the activation with 127. This check does not run a framework on a worker.

The primary heap holds 3,840 bytes. When both the loader and libSystem support
[`HEP1`](../sci-schema.md), the allocator can use another 2,048 bytes of the
existing activation-private queue page. Both pools share the allocator lock;
freeing a Block returns its storage to its own pool. The guest gains no new
mapping or grant. With an older loader or provider the primary limit remains.

The [instance storage control](../fixtures/darwin-objc-root/README.md#graphical-instance-storage)
checks 48 KiB of instances when the loader and all selected readers support
`INS2`, 16 KiB with `INS1` readers, and the original 4 KiB layout otherwise.
The private count table immediately follows the split instance storage; it
does not become a valid syscall buffer.

An AppKit activation can separately negotiate a 32 KiB general malloc pool
with [`GHP1`](../sci-schema.md). It does not enlarge the Objective-C object
arena. The [graphical heap client](../fixtures/darwin-objc-root/graphical-heap.c)
keeps 20 NUL-terminated file buffers live (24,576 file bytes, largest 5,679),
checks every byte, frees them, and reuses a single 32 KiB run. A subsequent
launch starts with fresh zeroed frames even if the previous launch left a
full run dirty. A missing acknowledgment preserves the legacy pool sizes.

For compiler-generated ARC ownership calls, `objc_retainBlock` copies a stack
Block through the same libSystem runtime. A heap Block's last release disposes
its captures, including when a strong ivar is cleared or an autorelease pool
drains. The [ARC client](../fixtures/darwin-arc-blocks/main.m) invokes each
callback after the creating frame returns and checks when its captured object
is destroyed. General Objective-C messages to Blocks, weak references to Blocks
and `JSContext` Block bridging remain unsupported.

The [memory client](../fixtures/darwin-memory/README.md) exercises overlapping
moves, 16-byte pattern fills and fortified fills. It also calls `strcmp`,
`strncmp` and `floor`, three libSystem imports in the Spectacle release.
Sparkle imports `strcoll`; the only supported locale is C, so it uses the
same unsigned-byte ordering as `strcmp`. All four run in the x86_64 guest
without another syscall or service. Changing locales is not supported.
Spectacle also imports `hash_create`, `hash_search`, `pthread_mutex_lock`
and `pthread_mutex_unlock`. The [cache client](../fixtures/darwin-strhash/cache.c)
checks copied keys, colliding bucket entries, the replacement callback and a
worker contending for a statically initialized default mutex. The mutex is
process-private; it does not implement the other pthread mutex types.
The [context client](../fixtures/darwin-context/context.c)
checks nested `setjmp`/`longjmp` in the single-thread, no-signals ABI, including
the zero-to-one return rule. `abort`, assertion failure and stack-check failure
end that activation with status 127 rather than delivering a Darwin signal.
The loader resolves `___stack_chk_guard` only with a nonzero per-activation
CPU random word in a private read-only/NX mapping. On both macOS and Space,
a [stack-protected executable and framework](../fixtures/darwin-bundle-import/stack-guard.c)
compare their imported addresses and values for equality before returning
through both compiler-generated checks. Without RDRAND, either image's
import refuses launch **before entry**; `ppt` does not require the guard.

Recognizing AppKit does not satisfy the rest of its imports. Its
entry calls `NSApplicationMain`; its Info.plist requests principal class
`NSApplication` and main nib `Spectacle`. The shipped `Base.lproj/Spectacle.nib`
is a binary keyed archive connecting the application's `delegate` outlet to
`SpectacleAppDelegate`. A [separate guest client](../fixtures/darwin-nib-delegate/client.m)
reads the archive bytes and follows the root outlet, not a string search. With
the release nib it reports `SpectacleAppDelegate`, then exits 6: the test
executable does not define Spectacle's class. With its own nib it allocates
the class named by the outlet, sets the application's delegate, and calls
that object's compiled method. The reader also decodes the release nib's 26
control connections. Both the status menu's Quit item (UID 142) and the Quit
button (UID 193) target `terminate:` on the application owner (UID 2). The
test dispatches a decoded action to a live target with its own two-object nib.
Separate [menu](../fixtures/darwin-menu/) and [dialog](../fixtures/darwin-dialog/)
clients use the release nib itself. The menu client selects the archived Quit
item. The dialog client constructs window 147 and its five children, looks
up button 193 by its location, and sends its action. Both terminate their own
guest process. Neither client runs Spectacle's delegate. The independent SDK
launch client instead enters ordinary startup with the release nib. Its own
delegate observes all 24 outlets and 27 actions connected before the first
launch notification. AppKit supplies `-[NSMenu submenuAction:]` and
`-[NSApplication orderFrontStandardAboutPanel:]` even when the client does
not reference their selectors. Connecting these actions does not present UI.
The SDK client can replace their implementations and observe the sends; the
stock implementations refuse dispatch because cascading submenus and the standard
About window are not backed. This is not signed-release acceptance.

On main, `-[NSApplication terminate:]` asks the current delegate's optional
`applicationShouldTerminate:` method before posting a termination notification.
A cancellation returns to the caller and permits another Quit request. With
approval, or no policy method, AppKit posts `NSApplicationWillTerminateNotification`
with the application as sender and then exits. A delegate can receive this
notification via `applicationWillTerminate:`. Deferred replies remain unsupported.

The [outlet](../fixtures/darwin-nib-binding/) and [delegate](../fixtures/darwin-framework-delegates/)
SDK clients preflight the complete 54-object, 51-link release plan. Its
owner-parented `NSFontManager` has no connectors. The class resolves; the
refusal instead names the archived application delegate, which those SDK
executables do not contain. No release outlet writes are published. The
[font-manager client](../fixtures/darwin-font-manager/) separately verifies
`+sharedFontManager` identity, factory initialization and size conversion with
the guest's `NSFont`. That does not implement text rendering or launch Spectacle.

In the release's Preferences action the archived source is cell 185, while
the sender passed to the delegate must be its owning button 182. The
[button-cell client](../fixtures/darwin-button-cell/) checks that replacing a
live button's cell switches its target and selector together and that the
action receives the button. This does not supply the release delegate.

The signed build 672 executable binds the four AppKit keys used by its shortcut
recorder, two Foundation error recovery keys and five AppKit notification or
user-info names. The [SDK client](../fixtures/darwin-text-keys/) reads the four
attribute values as NSStrings and retrieves dictionary entries with independent
equal strings. Binding those names neither draws the recorder nor delivers a
notification.

Foundation's `NSAppleScript` objects own their source and support copying.
No scripting component is bound: loading an existing compiled script or
attempting to compile or execute returns failure. A missing file instead
reports `fnfErr`. The [SDK client](../fixtures/darwin-applescript/) exercises
these cases, including ARC error-dictionary ownership.

Spectacle's shortcut recorder builds rounded paths, ovals and disconnected
lines. AppKit's `NSBezierPath` now owns that geometry per instance. The same
[SDK executable](../fixtures/darwin-bezier/) checks the element sequences,
curve bounds and subclass storage on both macOS and Space. Drawing still
requires a context. The signed release binds `NSBezierPath` at lookup 332.

The recorder's [NSColor SDK client](../fixtures/darwin-color/) creates device
RGB and calibrated gray values, blends shadows and highlights, and replaces
alpha without changing the original. `windowFrameColor` represents a named
color, not a screen sample. In the absence of a drawing context, `set`,
`setFill` and `setStroke` stop that guest activation. The unchanged release
binds AppKit's `NSColor` at lookup 335. That does not render the recorder.

AppKit's [NSEvent SDK client](../fixtures/darwin-event/) constructs key,
mouse and legacy tracking-rectangle events. Each event reports its own window
coordinates and flags; key events own their two strings and key code. No event
is posted or routed. The modal seat supplies normalized ASCII key-downs, not a
snapshot of physical key codes and modifiers: class-wide `+modifierFlags`
therefore refuses the read. There is no global event monitor. The signed
release binds `NSEvent` at lookup 339.

The [NSGradient SDK client](../fixtures/darwin-gradient/) checks two-stop
gradients on macOS and Space. Endpoints retain their original color models;
interior device RGB samples use premultiplied alpha. Gradient drawing is not
implemented. The signed release binds `NSGradient` at lookup 342.

The [paragraph and shadow SDK client](../fixtures/darwin-text-style/) builds
the recorder's attribute dictionary and drops its original owners. Each
mutable paragraph copy owns its alignment and line-break mode; copying one
produces an immutable snapshot. An `NSShadow` copies its color and carries
its own offset and blur radius. These are values, not rendering: `-[NSShadow
set]` still refuses the activation. This client does not launch Spectacle.

The same client checks Sloth's single-run `NSAttributedString` construction.
The loader resolves that Foundation import through the selected AppKit class
directory, as it does for `NSLayoutConstraint`. This does not select AppKit
for a Foundation-only client. The immutable value copies its string and
attributes, and reports one effective range in UTF-16 units. `redColor` is
calibrated RGB and `controlTextColor` is black in the fixed light appearance.
`NSTextField` copies a single run, projects its `stringValue` and paints an
opaque RGB or grayscale foreground. Assigning plain text clears the old run.
The [SDK modal](../fixtures/darwin-dialog/sdk-modal.m) exercises both paths
with keyboard dismissal. On relaunch, it assigns Return to `Finish review`
and mutates the original string. Both button and cell retain the copied value.
Tab focuses the checkbox. Space checks it and a click on its label unchecks
it. Both actions change the cell before calling the guest's selector. Return
invokes `Finish review` even while the checkbox has focus.

On a third launch `NSSearchField` takes focus through Tab or a click. It
accepts up to 255 printable ASCII bytes, with Backspace at the end. The
field scrolls to keep the caret visible. With `sendsWholeSearchString`
enabled, Return sends the field's action instead of activating the default
button. Otherwise each edit sends the action immediately, without a timer.
Clicking the clear control sends an empty string. The field and its
`NSSearchFieldCell` share one weak target and checked selector. Input still
requires the focused modal loan. There is no selection, IME or history menu.

During a modal callback, `NSApplication hide:` withdraws the focused window
through the existing surface loan, clears focus and detaches the graphics
context. `unhide:` in the same callback checks the renewed generation and
repaints the same controls with a new context. Repeating either operation
does not change the result. If a callback leaves the window hidden without
stopping the loop, Space returns `NSModalResponseAbort` instead of polling
a withdrawn seat. This is limited to one live modal, without background
reactivation or control over another application.

The modal loop only dispatches Return equivalents, not arbitrary shortcuts.
This does not exercise Sloth's startup, multiple attributed runs,
translucent ink, font changes or paragraph layout.

The [screen client](../fixtures/darwin-screen/) reads Space's full and usable
output bounds in AppKit's bottom-left coordinates. At 1.5× the same 1920×1080
output reports 1280×720 points, with a visible frame of `(0,28,1280,664)`.
Without display metadata authority `mainScreen` is nil and `screens` is empty.
Neither call grants surface or seat access. Both the screen client and the four
text-style comparison modes also ran against native AppKit on macOS 27.2.

AppKit's first export page is full. Its optional `ACX1` directory at offset
4064 names an aligned table in the existing RX body: two little-endian u32s
give the body-relative table offset and row count (1–128); each row holds
body-relative symbol and class-object offsets. Only ObjC2 class and metaclass
symbols with matching metadata are accepted. Libobjc feature bit 15 enables
body class discovery; older runtimes cannot bind these additional classes.
The primary export rows and main-only execution policy do not change.
The packager allows 17 pages for legacy AppKit images and 39 pages
(156 KiB including the header) for `AKT4`. The latter maps its body at
`0x50182000`. The loader reserves the remaining main-only slot for WebKit.
At the limit, the XML worker test checks that WebKit and both AppKit regions
remain non-executable on the worker and that the next launch succeeds.

The [graphics-context SDK client](../fixtures/darwin-graphics-context/) paints
clipped rectangles on the window that holds the modal loan. During painting,
AppKit selects that window's context; on return it restores the previous
selection. Closing the window ends the context's access to the loan. The
signed Spectacle executable binds `NSGraphicsContext` at lookup 343.

The [Foundation JSON client](../fixtures/darwin-json/) parses shortcut-shaped
arrays and dictionaries and writes compact or pretty JSON. The same x86_64
client checks values, escaped strings and error reporting on macOS and Space.
In Space, the default-list fixture also encodes and reads back all 18 default
shortcuts and both strings in each pair, in memory and after closing and
reopening a guest scratch file. This does not persist preferences between
activations. JSON array construction admits 32 entries; a 33rd is refused. The XML
reader retains its separate 16-result limit.
The signed executable binds `NSJSONSerialization` at lookup 344.

The [Foundation keyed-coding client](../fixtures/darwin-keyed-coding/) reads a
shipped Spectacle 0.8.6 `ZKHotKey` binary archive through a registered class
alias. Guest `initWithCoder:` reads its three fields. The reverse path invokes
guest `encodeWithCoder:`. Python's plistlib read the resulting archive, and
Apple's `NSKeyedUnarchiver` on macOS 27.2 decoded all 303 guest-produced bytes
into the expected object (`Independent`, −17, 4886718345).
Only a static main-image guest class directly derived from NSObject can receive
the callback. The provider snapshots NSData and validates the archive before
class selection. This profile admits one root, eight fields (integer, nil or
ASCII string), up to eight aliases, and at most 3,840 input bytes subject to
available guest memory. It does not implement unrestricted graph decoding,
NSSecureCoding, or exception-safe reclamation of abandoned coding sessions.
The unchanged signed executable resolves `NSKeyedArchiver` and
`NSKeyedUnarchiver` at lookups 345 and 346. The callback proof uses the
separate SDK client.

The [set client](../fixtures/darwin-shortcut-sets/client.m) tests the release's
bundle-ID lists, member ownership, immutable snapshots and both SDK import
ordinals. Mixed NSNumber comparisons round to binary64; integer-only pairs
retain their full precision. The same x86_64 client checks the boundary at
2⁵³ on Space and macOS 27.2. In the signed release, `NSMutableSet` (349),
`NSParagraphStyle` (354), `NSScreen` (355), `NSSet` (356) and `NSShadow`
(357) bind. With the status-item classes, both images' registered protocols
and Sparkle's own readable linker tables, the original executable enters
`main` at `0x100001c57` and calls `NSApplicationMain`. The signed launch
passes main-nib preflight and enters Sparkle's `-[SUUpdater initForBundle:]`.
`+[NSBundle bundleForClass:]` distinguishes Spectacle's executable from the
selected framework without loading another image or granting access to its
resources. In `-[SUUpdater registerAsObserver]` both defaults registrations
return (`0x51028ab1` and `0x51028b1c`). Sparkle's `SUHost` reads the main
bundle identifier from its selected `Contents/Info.plist`. The signed release
receives `com.divisiblebyzero.Spectacle` at `0x51018817`, then asks the same
bundle for `SUDefaultsDomain` via `objectForInfoDictionaryKey:` at `0x510188a8`.
That key is absent, and the call returns nil at `0x510188ab`, as on macOS.
Sparkle sends `setDefaultsDomain:` with the identifier at `0x51018935`.
The setter returns at `0x51018938` with the identifier in SUHost's ivar.
At `0x510189c6` Sparkle sends `isEqualToString:` with that same pointer as
receiver and argument. It receives YES at `0x510189c9` and finishes
initializing `SUHost`. At `0x51026d6d` the updater sends itself
`performSelector:withObject:afterDelay:` for `startUpdateCycle`, with nil and
a zero delay. The send returns at `0x51026d70` with one callback in the guest
main queue. Nib initialization finishes without calling `startUpdateCycle`.
AppKit posts its exported, immutable `NSApplicationWillFinishLaunchingNotification`
without allocating a copy. With the original bounded heap, the next failure
is a 64-byte observer registration for `NSApplicationDidFinishLaunchingNotification`:
libSystem returns null and Foundation exits 127 before the delegate runs.

Foundation accepts void notification selectors that take either the notice or
no argument. macOS delivers both, including when they observe the same post.
With the `HEP1` pool, Spectacle's own
delegate registers `enableStatusItem` and its workspace observers. It then
finds `Defaults.plist` and sends `initWithContentsOfFile:` to an allocated
NSDictionary at `0x1000139f3`. The signed app receives the dictionary at
`0x1000139f6` and returns from `registerDefaults:` at `0x100013a09`,
including registration of the plist's empty array. It next asks NSWorkspace
for `frontmostApplication` at `0x1000040a4`. AppKit can report the current
activation only while its surface has seat focus. With the separate graphical
instance arena the signed app constructs its calculator and a non-nil JSContext.
The exception handler setter at `0x100014696` returns to the app. Its next
send, at `0x1000146bc`, assigns the calculation registry as a JS global;
the exception-handler-only provider exits 127 here, before the dialog.

Delayed performs accept a compiled app or framework selector on main. The
eight-entry guest main queue shares capacity with ordinary dispatch blocks;
each request independently retains its target and argument. Zero delay needs
no clock right. For positive finite delays up to INT32_MAX seconds, libSystem
acquires an activation-local SYSTEM_CLOCK right through the grant-checked host
RPC. It adds one 10 ms tick for sampling uncertainty and rounds up the delay.
At drain, it runs the first ready job in insertion order, skipping future jobs
and polling the guest clock only when necessary. AppKit enters this drain only
after both launch notifications. No host clock, alarm or worker redirection is used.

The NSObject class cancellation method removes all pending requests with the
same target and selector spelling, and an identical or `isEqual:` argument
(nil matches only nil). A miss does nothing. A snapshot pins the candidate
blocks across equality calls, so a reentrant submission is not an earlier
request. Delivery removes the job before sending its current IMP: void, with
zero arguments or one object. The copied block releases both objects on final
disposal. The original FRC1 instance-method pointer remains in place; the
optional class-method pointer occupies its old zero word. Without the new
libSystem queue entry, zero delay still uses dispatch_async, while positive
delay and cancellation are unsupported. Other run-loop modes, scheduled NSTimer,
updates and networking are not part of this slice.

`isEqualToString:` compares the UTF-16 length and code units of the two
strings. Distinct Foundation and CF representations can compare equal, and
an embedded NUL does not terminate the comparison. This adds no `isEqual:`
or hash override and does not change which objects a property can retain.

With paired providers, each bundle cache owns one root-counted NSString
subclass instance for its identifier. `copyWithZone:` retains and returns the
immutable instance. Other Foundation strings do not gain this ownership
contract; libobjc's existing property and weak checks still apply.

Foundation selects the manifest by the receiver's executable path, independently
of its signing identity. CoreFoundation reads it through guest file descriptors.
The [signed-release dialog check](../fixtures/darwin-dialog/README.md#testing-the-signed-release)
uses an image verified and packaged on macOS. Selecting Sparkle's manifest,
Spectacle's asset catalog, defaults and scripts alongside its main nib does
not fix allocation failures on the smaller profiles. On the 48 KiB
graphical profile with cancellable main-queue selectors, Spectacle 1.2 build
672 opens its own accessibility dialog. The QEMU release check matched both
labels and button titles against independent Geist Regular masks and checked
the artwork against the app's catalog. The modal renderer supports printable
ASCII at 14 px. Dragging off Quit and releasing left the dialog open;
clicking Quit exited with status 0 and cleared its surface. Confirming Open
System Preferences with Return reached Spectacle's own missing `Security.prefPane`
diagnostic. The app then passed a nil path to `fileURLWithPath:` at
`0x100003668`. CoreFoundation refused it, exiting 127 and clearing the surface. Two more
launches started with neutral focus and accepted keyboard Quit. The kernel fits
the stock Inauguration boot layout (writable data at `0x200000`), without a
relocated compiler or ARM Mach services. This verifies the dialog, not
global shortcuts, window management, software updates or AppKit apps in general.
For `bundleIdentifier`, the reader accepts at most 4096 bytes of the startup
reader's flat ASCII XML dictionary profile and one nonempty `CFBundleIdentifier`
string of up to 255 ASCII letters, digits, hyphens or periods. Missing, malformed
and unsupported manifests yield nil.

`CFBundleCopyInfoDictionaryInDirectory` takes an absolute guest file URL. It
tries `Contents/Info.plist`, `Resources/Info.plist` and then `Info.plist`
relative to that directory. It can only read files exposed to the activation.
The caller owns the decoded dictionary and releases it with `CFRelease`.

Keyed lookup validates the entire selected manifest and returns a Boolean, an
immutable ASCII string of up to 1023 bytes, or an array of up to 32 such strings.
It compares the key's bytes and length. An absent or duplicate queried key
returns nil, as does an unsupported value. The returned value follows the
guest's existing deferred-return ownership rules. There is no localized
override, binary plist parser, or fallback from a framework to the main bundle.

`-[NSBundle infoDictionary]` returns an immutable snapshot of the same selected
manifest. It admits at most 32 unique keys and fails the whole read on any
unsupported value. The [class-bundle SDK client](../fixtures/darwin-class-bundle/)
retains distinct app and framework dictionaries across a pool drain and checks
selection, malformed and oversized inputs. The file initializer below keeps
its separate 16-key limit.

`-[NSDictionary initWithContentsOfFile:]` opens the caller's guest path through
libSystem and uses the same 4096-byte XML reader. It accepts at most 16 unique
keys (up to 1023 ASCII bytes each) and the value types above, including
`<array/>`. The dictionary copies keys and retains values. Empty arrays reuse
the immutable empty NSArray; nonempty arrays own their strings. Missing,
malformed or unsupported input returns nil. The [resource-path SDK gate](../fixtures/darwin-resource-path/)
changes the contents at one path, registers the decoded defaults, releases the
dictionary, and reads the values back. Neither reading nor registration grants
access to unselected files. The [defaults gate](../fixtures/darwin-user-defaults/)
checks that explicit application values override registered values and that
removing an explicit value exposes the registered value again. Registration
lasts for one activation.

## ARMv6 iPhone app coverage

Space checks these ARMv6 binaries through the same user-mode translator on x86_64.
It runs without an Apple kernel and refuses entry when required imports are missing.

| Original release | What the app does on Space | Limit |
| --- | --- | --- |
| [MobileTextEdit 0.3.0 and 0.3.1](../fixtures/arm1176-runner/README.md) | Both original ARM releases accept pointer placement, mid-line insertion and deletion, Finder press and drag-off, and cancellation of Open and Save As. After relaunch, QEMU checks that `/tmp/a` reopens as `again`. Save replaces it with `ago` and New discards an unsaved `x`. After saving `blue` to `/tmp/b`, the second and first Recents rows restore `blue` and `ago` respectively. Both exits return status 0. | Recents lasts one launch. The app requests an unsupported atomic preferences write outside scratch storage. Input uses the hardware keyboard. Finder launch remains unsupported. |
| [MobileTextEdit 0.2.0](../fixtures/arm1176-runner/README.md) | The unchanged ARM release opens a blank editor. QEMU verifies focused typing, New, Backspace, continued editing after Save, two clean exits and fresh input on relaunch. | This release checks for a MobileStudio launch plist instead of opening the v0.1 argument. No document reopening or MobileFinder launch verified. |
| [MobileTextEdit v0.1](https://storage.googleapis.com/google-code-archive-downloads/v2/code.google.com/mobiletextedit/MobileTextEdit%20v0.1.zip) | New clears the document, Backspace corrects a typo and Save writes `/tmp/mynewfile.txt`. The editor also edits a selected bundle copy and [creates a named document](../fixtures/arm1176-runner/README.md) without a seed file. All three reopen independently. Soft wraps preserve the saved text. Ctrl-Q exits with status 0 on all eight focused launches. | `--keep-tmp` lasts only until reboot. The app displays Saved even when the guest filesystem refuses a bundle write. Open requires MobileFinder. |
| MobileTerminal [v19](https://storage.googleapis.com/google-code-archive-downloads/v2/code.google.com/mobileterminal/Terminalv19.zip), [R53](https://storage.googleapis.com/google-code-archive-downloads/v2/code.google.com/mobileterminal/TerminalR53.zip) and [R54](https://storage.googleapis.com/google-code-archive-downloads/v2/code.google.com/mobileterminal/TerminalR54.zip) | v19 accepts input after a click in the lower editor. R53 and R54 start with keyboard focus, display `Welcome!`, accept Backspace and report `19 50` for `stty size`. All three quit with Ctrl-Q (status 0) and accept fresh input after relaunch. | Tab revokes focus (status 1). Quitting the app does not establish clean exit on child EOF. |
| [iPhone Sudoku 1.0.2](https://storage.googleapis.com/google-code-archive-downloads/v2/code.google.com/iphone-sudoku/sudoku-1.0.2.zip) | Opens its board, reports “Not Solved” for an incomplete board and “Solved!” for a solution entered by tapping. Confirming **New Game** loads the second bundled puzzle. Cancelling keeps the edits. | The [gameplay check](../fixtures/arm1176-runner/check-sudoku-window.py) uses a focused foreground surface. It does not establish save and restore across launches. |
| MobileTerminal [v69](https://storage.googleapis.com/google-code-archive-downloads/v2/code.google.com/mobileterminal/Terminalv69.zip), [r73](https://storage.googleapis.com/google-code-archive-downloads/v2/code.google.com/mobileterminal/Terminalr73.zip) and [v85](https://storage.googleapis.com/google-code-archive-downloads/v2/code.google.com/mobileterminal/Terminalv85.zip) | With a focused work surface and a selected ARM shell, all three original apps accept keyboard commands, display child output and reap the child on exit. Ctrl-Q exits 0 with a pending command. Each relaunch starts with an empty transcript. The apps' SIGCHLD handlers exit 1 on shell exit. | The test shell supports `echo`, `stty size` and `exit`. The raw PTY has no local echo. The plain-text buffer holds 255 UTF-8 bytes. There is no on-screen keyboard or WebKit. |
| [iPhone Chess r23](https://storage.googleapis.com/google-code-archive-downloads/v2/code.google.com/iphone-chess/Chess-r23.zip) | The [original executable](../scripts/check-arm1176-macho.py) resolves all 229 references. With display metadata and a work surface it configures both sheets, checks for saved moves and enters `newGame` with either a missing or empty `board.plist`. | Selecting `gnuchess` grants read access only. The 261,296-byte engine exceeds the 16 KiB child limit. The reader retries a closed descriptor after reaping the failed child. No playable board or audio output yet. |

The [ARM SDK client](../fixtures/arm1176-runner/files-sdk.m) checks decimal and
punctuation membership, first matches, empty strings and misses. Searches on
guest strings return UTF-16 ranges, including a two-unit digit after an emoji.
Sealed ASCII literals also support the search. The [range tables](../fixtures/darwin-character-set/)
come from macOS 27.2, while the class ABI follows iPhone OS 1A543a.

The [animator client](../fixtures/arm1176-runner/transform-sdk.m) exercises
the ARM Darwin half-second argument, retained animation descriptors, clock
sampling and removal. It does not drive display frames. The firmware
`libgcc_s_v6.1.dylib` supplies four integer helpers and binary32 addition,
subtraction and division. The latter three require the exact 1A543a owner.
A separate
[ARM provider](../services/darwin-armv6-armfp.c) implements unsigned conversions
to float and double for `libarmfp.dylib`. MobileTerminal imports no symbols
from this library. The loader accepts R54's timestamp 1185904369 and r73's
1185821113 only as dependencies without exports. Unknown timestamps still prevent entry. The
[conversion client](../fixtures/arm1176-runner/armfp-sdk.c) checks the result
bits through `UINT_MAX`, including rounding ties.

The [image client](../fixtures/arm1176-runner/image-sdk.m) loads the original
`Default.png` and `vanish.png` from selected bundle rows. The CPL3 translator
decodes noninterlaced 8-bit RGB/RGBA PNGs into two read-only raster slots
(64 KiB input and 262,144 pixels per image, 16 selected-file attempts per launch).
LayerKit retains the pixels independently of the image wrapper. QEMU checks
pixel values, alpha, slot reuse and rejection of writes and stale reads.
MobileTextEdit presents selected rasters as push-button backgrounds on its
granted work surface. This does not establish general CoreGraphics support.

The [keyboard view client](../fixtures/arm1176-runner/keyboard-view-sdk.m)
checks frame changes, active keyboard lifetime and return-key state shared
with `UIKeyboardImpl`. An isolated guest executes the original `ShellKeyboard`
getter for `_kbOut`. This does not show a keyboard or deliver taps.

The [text view client](../fixtures/arm1176-runner/textview-sdk.m) checks
detached text storage, editing flags and scrolling geometry. An isolated guest
runs MobileTerminal's four original `ShellView` methods for assigning the
keyboard and main view and toggling capture. It does not run the initializer,
render the text or route keyboard events.

The [loupe client](../fixtures/arm1176-runner/loupe-sdk.m) checks detached
point history, vertical offsets and source ownership. A separate guest runs
MobileTerminal's original `drawRect:` override on a subclass. It draws nothing.
This does not establish category registration, magnification or live rendering.

The [keyboard client](../fixtures/arm1176-runner/keyboard-sdk.m) checks a shared
keyboard's capitalization and correction preferences, and retains an old instance
across replacement. The loader prepends instance methods from one category per
provider class to a private, read-only method list. A [separate observer](../fixtures/arm1176-runner/category-client.c)
exercises MobileTerminal's two `disableAutoCaps` overrides and the provider's
original `retainCount`. These methods do not deliver input or display a keyboard.

The [focused release check](../fixtures/arm1176-runner/check-focused-input.py)
sends PS/2 keys to the visible key window. Only its attached, editable first
responder receives them. The app writes input to the master and reads output
on a `UIView` heartbeat before each focused wait. This is event-driven, not
a periodic timer. The test compares prompt and output pixels for two commands,
then checks exit, clean relaunch, an unknown command and Tab revocation.
The original app's `SIGCHLD` handler calls `wait` and exits 1. A separate
[control](../scripts/check-arm1176-macho.py) returns the child's changed
status of 37 through the parent.

The [ARM pipe client](../fixtures/arm1176-runner/pipe-client.c) exchanges binary data with one interpreted `forkpty` child through two launch-owned Darwin pipes. The child runs until it needs input or exits. Parent and child share one instruction budget. This raw terminal supports window-size queries and hangup, without line editing or process groups.

The parent can use `kill` to probe its suspended child, stop or resume it,
or terminate it with `SIGHUP`, `SIGTERM` or `SIGKILL`. A stopped child cannot
consume input: master writes return `EAGAIN`. `waitpid` reports the latest
stop or continuation once with `WUNTRACED` or `WCONTINUED`, without reaping.
Only termination delivers `SIGCHLD`. Guest PIDs never select host processes.

MobileTerminal v19 uses separate output and input views. In QEMU, a key before
focus leaves the command untouched. Clicking the lower editor lets the app
submit `echo hello` and `stty size`. The latter prints `0 0` because this
release passes no window size. Its startup `ls -l` reports `ls: not found`.
The app polls output before submitting input, so UIKit gives its heartbeat
one follow-up turn after a key. Tab revokes focus and ends the activation.
This is not a clean exit: v19 keeps reading after child EOF.

All six releases also exercise a separate quit path. After `echo fresh`
appears, the test leaves `echo pending` unfinished and sends Ctrl-Q to
UIKit. The guest exits 0. A fresh prompt and the next command's output
verify that neither the transcript nor pending input survives relaunch.

MobileTerminal's child looks for `/bin/login` and falls back to `/bin/sh`.
Only a running PTY child can resolve `/bin/sh`, and only when the packager
selects `--bundle-helper Guest/bin/sh` in the current bundle. Selecting the
same bytes at the same path with `--bundle-resource` leaves `/bin/sh` absent.
No host paths participate.
The [test interpreter](../fixtures/arm1176-runner/shell.c) implements three
built-ins without POSIX shell syntax. `stty size` reads the guest terminal
through `TIOCGWINSZ` on stdin. At `forkpty`, v69 supplies 19 rows and 50 columns
and v85 supplies 15 rows and 41 columns. The same child reports 7 rows and 1024 columns in the independent
pipe test. The ARM child handles Backspace and DEL
on its pending ASCII line. The focused QEMU check sends Backspace at the
empty prompt, types `echo redx`, erases `x` and checks the rendered `red`
before exercising exit and relaunch. After `exit 43` v69, r73 and v85 exit with their
own status 1. Relaunch starts with an empty prompt. The separate pipe client verifies split commands,
unknown-command diagnostics and the exit status observed by the parent.

A child can replace itself once with an explicitly selected ARM Mach-O helper
at the bundle root. The [helper cursor](../sci-schema.md) excludes ordinary
resources, even byte-identical copies. It does not supply Sloth's native
`/usr/sbin/lsof` or implement macOS `NSTask` launch.
The [replacement test](../fixtures/arm1176-runner/exec-child.S) exercises `execlp`
with a terminal and `execve` with redirected pipes. The parent resumes with its own
memory and can reap the child. Neither call starts a host process. The file
and its zero-fill sections share a 16 KiB child budget. Each declared
zero-fill extent has separate writable, non-executable storage. The loader
rejects a combined overflow before replacing the child.

An ARM replacement can now wait for input from its parent over an inherited
pipe. The parent can close its copies of the child's ends, send input, read
the response while the child is still alive and close the last writer to
deliver EOF. These are cooperative turns in one interpreter. The
[SDK reader](../fixtures/arm1176-runner/pipe-reader-sdk.m) starts a detached
`NSThread` while the replacement waits on a pipe. It reads the reply before
the child exits, observes EOF and reaps the child. Closing the pending reader
cancels its read even if main reuses the descriptor. This tests the pipe
pattern Chess needs with a small ARM child, not the bundled chess engine.

[Reproduce the ARM release checks](../fixtures/arm1176-runner/README.md#reproduce).

## Crossing a CPU boundary without a guest OS

On x86_64 Space, a matching Intel Mach-O uses the native CPL3 path. For **static ARMv6**,
the Darwin loader checks the 32-bit Mach-O layout and initial thread state,
then gives an A32 interpreter the instruction range and 16 guest registers.
The interpreter knows no Mach, BSD, Linux or Windows call numbers. It stops on
`SVC`; the Darwin adapter recognizes only the exit convention (`svc #0x80`,
`r12 = 1`, status in `r0`). This static path needs no x86 libSystem page.

The [ARM fixture](../fixtures/darwin-armv6-exit.S) uses register arithmetic
and a branch to compute its exit status. The interpreter checks instruction
fetches and limits each run to 16,384 instructions. A [freestanding C entry](../fixtures/darwin-armv6-stack.c)
compiled for ARMv6 iPhone OS reads a literal from its text, writes a stack
word, replaces one byte and exits 69. The adapter supplies a cleared 4 KiB
stack. Immediate-offset `LDR`, `STR`, `LDRB` and `STRB` check the full span;
on a text-only launch, only the stack is writable. A static Mach-O can also
supply one separate 4 KiB RW/NX `__DATA` segment: its `__data` bytes are
copied from the file and the remaining bytes (including optional `__bss`)
are cleared on each launch. Only `__text` can be fetched.

The [QEMU check](../scripts/check-darwin-armv6-memory.py) exercises `AND`,
`EOR` and `ORR` with both rotated immediates and registers shifted by an
immediate `LSL` count. The fixtures combine `0xa5` and `0x3c` in the high
or low byte and exit 36, 153 and 189 respectively.

`AND`, `EOR`, `ORR`, `BIC`, `MOV`, `MVN`, `ADD`, `SUB` and `RSB` accept
rotated immediates or register operands with
immediate `LSL` (0–31), `LSR` or `ASR` (1–32), and `ROR` (1–31). An encoded
zero means 32 for `LSR` and `ASR`. Shifting `0xa5000001` right by one gives
a high byte of `0x52` with `LSR` and `0xd2` with `ASR`, which copies bit 31.
Rotating `0x25000001` right by one yields a high byte of `0x92`. Static
Mach-O fixtures also check counts 31 and 32 and both signs. The interpreter
rejects conditional execution, flag updates, PC destinations, register-specified
counts and `RRX` for these instructions. `RSB` subtracts the first source
from the shifted operand, so `rsb r0, r1, #0` negates `r1` modulo 2³².

Unconditional `BX` accepts aligned A32 targets within executable text. A
fixture calls a leaf with `BL` and returns with `BX LR`. `B`, `BL` and `BX`
validate the destination before updating PC or LR. Branches consume the
same instruction budget as arithmetic. Thumb and `BLX` remain unsupported.

The check also executes Sudoku's first five A32 instructions in a static fixture. It
supplies its own argument count and checks that the post-index load, shifted
index and aligned stack select the expected words. This exercises the CPU
instructions, not the dynamic loader or the release's startup stack.
The next branch reaches `__start`, which saves `r7` and `lr` on the stack.
A separate nested-call fixture exercises that prologue and returns through
`pop {r7, pc}` twice. Register-list transfers validate the entire guest stack
range and the saved A32 return address before touching registers or memory.
Another static fixture executes the five A32 instructions of Sudoku's
`dyld_stub_binding_helper`: it pushes two words with pre-index writeback,
reads two PC-relative literals, then loads PC through a guest pointer.
The target reads both words and exits 104. The target cell belongs to the
fixture, not dyld. An invalid target stops before writing back the base;
this interpreter does not support dynamic binding or Thumb interworking.
The static interpreter is kernel-linked software, **not** an isolated SCI service.

For **dynamic ARMv6**, record 20 still holds the executable selected by the
packager, including the original `CFBundleExecutable` of a flat iPhone `.app`.
If `MH_DYLDLINK` is set, `darwinrun` requires a separate record 45:
`SPARMv1\0` followed by an x86_64 Mach-O. The ordinary native loader checks,
binds and enters this translator at CPL3. Only during that activation, a private
trap (`0x3000103`) copies record 20 into writable translator memory. The caller
supplies an address and a capacity of 96 KiB (64 KiB for older translators).
Images larger than the supplied capacity are refused before copying. This is
a file limit, not a grant to map additional executable pages. The resource
reader still transfers at most 64 KiB per read.
The trap neither opens a guest-supplied path nor exposes a kernel address.

The [user-mode inspector](../services/darwin-armv6-macho.c) checks segment and
section extents, protections, A32 `LC_UNIXTHREAD` entry, dylib ordinals,
undefined symbols, indirect slots and external relocation targets. After all
references resolve, the translator binds the guest addresses and applies
supported 32-bit external data relocations with their in-place addends. The
single-threaded libSystem profile supplies `__exit`, `_memset` and `_errno`;
libobjc supplies direct legacy instance-method dispatch. No slot points into
x86 provider code. The compiler-built exit fixture reads the A32 startup stack and
calls that veneer through its original stub. `darwinrun compiled`, `darwinrun
compiled arg`, and `darwinrun compiled A B` exit 119, 132 and 242 respectively;
the last checks terminated argv, empty envp and the selected executable path.

In the [QEMU gate](../scripts/check-arm1176-macho.py), ordinary `darwinrun
Sudoku` selects the unchanged release, finds entry `0x2310`, six segments, ten
dylibs, 56 imports, 72 indirect references and 36 relocations. The first stub,
`___keymgr_dwarf2_register_sections`, now binds to the guest's single-image
registry. Normal `exit` runs the activation's `atexit` handlers in reverse
registration order; `_exit` skips them. Resolved imports include the stub
and slot for `putchar`, the four Objective-C send variants
and the `CGRectContainsPoint` hit test. The translated `putchar` writes one
byte through the activation's stdout. Neither output nor hit testing grants
the app input or a surface.
The foreground `_UIApplicationMain` and GraphicsServices `_GSEventGetLocationInWindow`
bind. The [guest `atoi`](../fixtures/arm1176-runner/atoi.c) parses signed
decimal prefixes from checked ARM memory. The read-only `fopen`, `fread` and
`fclose` adapter uses the activation's immutable bundle namespace and two
independent streams. ARM `malloc` and `free` manage a private 4 KiB guest heap;
only the requested bytes of live allocations are accessible, and none can be
executed. ARM `perror` passes the checked prefix and ARM errno to Space's linked
Darwin diagnostics. Denying the serial grant produces no diagnostic and sets
ARM errno to `EACCES`. A [guest formatter](../fixtures/arm1176-runner/printf.c)
reads word-sized Darwin variadic arguments and writes through the same checked
stdout as `putchar`. Its libSystem provider binds the non-lazy slot `0x60f8`
to the read-only [ARM32 default rune locale](../fixtures/arm1176-runner/README.md#arm32-default-rune-locale),
not the later x86_64 object. The [early ARM cthread hook](../fixtures/arm1176-runner/README.md#early-arm-main-pthread)
initializes a single guest pthread in r9 with its actual stack, main-thread send
right and lazy MIG reply cache. It creates no thread. The ARM provider can
query its task's special ports and install a live send object in its own
bootstrap slot. That slot starts empty; Space supplies no bootstrap server.
The once-only Mach initializer at `0x60f4` now binds. Through the historical
CRT caller it obtains the task and reply rights, system clock, zero-count
semaphore, recycle receive right and registered-port snapshot, and initializes
guest page geometry and the locale TSD key. [Coverage and limits](../fixtures/arm1176-runner/README.md#mach-initialization-activation-rights-and-page-geometry).
The unchanged release resolves 108/108 references. Foundation's absolute
pool dependency at `0x6004` is not the class receiver at `0x8000`. A separate
[SDK guest](../fixtures/arm1176-runner/pool-sdk.m) executes the release's pool
sends and measures nested deferred releases. All 18 constant-string class
relocations resolve to the ARM CoreFoundation provider; a [separate client](../fixtures/arm1176-runner/check-cfstring.py)
reads the original ASCII descriptors and payloads. Six UIKit class dependencies
and both CoreFoundation-owned `NSObject` dependency words now resolve to zero,
not to class pointers. `NSObject` requires the ARM Foundation guest provider.
CoreFoundation's `NSArray` and `NSMutableArray` dependency words at `0x6020`
and `0x603c` also resolve to zero. The [ARM SDK client](../fixtures/arm1176-runner/array-sdk.m)
uses the separate connected receivers; it exercises the original alert button array sends,
mutable insertion, indexed lookup and element ownership. UIKit's `.objc_class_name_UIAlertSheet`
at `0x601c` resolves to zero. The connected 96-byte sheet at the separate class reference
supports one to three buttons on the focused work window. The [QEMU gate](../fixtures/arm1176-runner/check-navigation.py)
checks original alert and delegate methods in a separate guest, including actual scanout, dismissal and a `newGame` observer.
It also builds a sheet incrementally and clicks each of three buttons at both output scales. This is separate from the Chess launch.
Libobjc's `.objc_class_name_Protocol` at `0x6038` and Foundation's `.objc_class_name_NSNumber`
at `0x6030` bind to zero. The [SDK guest](../fixtures/arm1176-runner/protocol-sdk.m) uses the
separate receivers. It looks up the original local `NSCoding` record by name, checks direct
adoption and its required instance method descriptions, and boxes signed integers and floats.
All five remaining class dependencies now resolve. Four belong to Foundation;
`NSMutableDictionary` belongs to CoreFoundation. A [separate SDK executable](../fixtures/arm1176-runner/check-foundation-files.py)
executes the release's `gameDataExists` and `pathToDataFile` IMPs, selecting or withholding
`game.dat` changes the result. It enumerates selected puzzle names and exercises dictionary
ownership. Archive and unarchive sends refuse; they do not write or invent a board.
Sudoku requires LayerKit but imports no symbols from it. Space's ARM UIKit now
creates a detached `LKLayer` for a frame-initialized view. A [separate SDK guest](../fixtures/arm1176-runner/check-layerkit.py)
reads mutated layer geometry through the original `ZBBoardView bounds` method without
acquiring any surface. This does not implement LayerKit rendering. The translated
[CoreSurface guest](../fixtures/arm1176-runner/check-coresurface.py) can allocate, lock,
write and release private BGRA storage, not present it. Sudoku has no imports from
CoreSurface. Its mandatory cross-toolchain libgcc has an independent
[four-helper ARM provider and SDK gate](../fixtures/arm1176-runner/README.md#ordinary-launch),
not a firmware `/usr/lib` alias. Both launch modes now enter the original CRT and `main`.
Plain launch is denied display metadata. With a focused work surface the app builds
81 cells and draws the selected puzzle. The focused seat delivers the press to its
board view; the original methods edit the cell and check the puzzle. A separate
[SDK-compiled client](../fixtures/arm1176-runner/ordinal-client.c)
writes through `errno+1`, reads via the independent `errno` slot, and calls
an Objective-C method. Changing argv changes its exit status from 40 to 56.

For local Objective-C 1 classes the translator connects and seals the class
and metaclass records before entry. An [ARM guest](../fixtures/arm1176-runner/check-objc1.py)
executes Sudoku's class-send instructions with a local subclass. Its inherited
`+class` returns the subclass object in `r2`, the argument the historical
`UIApplicationMain` expects. With UIKit and Foundation selected, a second
client allocates that subclass and executes Sudoku's termination method on
explicit request. Only its board-view field receives `save`. This is a method
call, not a system quit. The translator also recognizes `UIView` as the parent
of `ZBBoardView`. A [separate ARM client](../fixtures/arm1176-runner/view-client.c)
executes Sudoku's original `bounds` method on two detached views with different
frames. Their subclass fields remain at offsets 28 and 32. The release's
`__cat_inst_meth` section at `0x8698` contains `NSCoding` protocol method
descriptions, not category implementations. Inspection validates those records
and the pointer slot for `SudokuController.board`, and now connects all release class
references in inspection mode. A [separate ARM client](../fixtures/arm1176-runner/work-area-client.S)
executes the original `fullScreenApplicationContentRect` send. With the display
metadata grant it reads the compositor's logical work area; without the grant
the read fails. The [window client](../fixtures/arm1176-runner/window-client.S)
executes the release's 284-byte sequence that queries the work area, constructs
the `UIWindow` and shows it. With `--display-info --work-surface`, it presents
a borderless window at the output's physical scale. The [scanout check](../fixtures/arm1176-runner/check-work-scanout.py)
uses the fixture's five colored marks to verify the edges, hide, re-show and
release at 100% and 150%. A [second client](../fixtures/arm1176-runner/fill-client.S)
executes the first 256 bytes of Sudoku's `ZBBoardView.drawRect:` using a
fixture-supplied rectangle. Its original instructions obtain the current
context, select opaque white and fill the rectangle. The fixture adds colored
overlays to test clipping and alpha blending. Hiding the window invalidates
the drawing handle. The `GRID` build of this client instead executes the complete
original `drawRect:` method. With a nil controller and a 90×138-point rectangle,
the original loop draws the empty grid into the loan and the client submits it.
The same scanout gate checks line widths, spacing and fractional edges at both
scales, plus a separately supplied diagonal. No cell contents, UIKit redraw
callback or running Sudoku session are claimed.
The [state client](../fixtures/arm1176-runner/gstate-client.c) separately
executes three original `renderCell:` call sites. Nested restores recover fill
and line width without rolling back the current path, text matrix or pixels.
The [text client](../fixtures/arm1176-runner/text-client.c) supplies four cells
to the release's `drawRect:`. The original `renderCell:` selects Arial and draws
the nonzero values into the window. The adapter maps Arial to Geist Regular and
Courier to Geist Mono Regular, retaining each face's bearings and advances.
Changing just the values changes which cells contain ink. The
scanout check compares both sets of cells at 100% and 150%. This is a separate
instruction fixture, not a screen from the full release.
Only a focused work loan carries seat input. A [pointer client](../fixtures/arm1176-runner/event-client.c)
receives real left press, drag and release events in its principal's `handleEvent:`.
The GraphicsServices getter returns the window-local position in points only for
the current callback's borrowed pointer event. There is no default UIView hit
testing or multitouch. A [foreground launch client](../fixtures/arm1176-runner/launch-client.c)
executes the original call to `UIApplicationMain` and forwards focused PS/2 keys
to a `forkpty` child. The child converts lowercase input to uppercase. The parent
reads those replies from the master and reports them on serial. The QEMU check
distinguishes normal child exit from hangup, then checks the app's termination
hooks. This exercises a fixture, not MobileTerminal's text view or a shell.
A separate [cell client](../fixtures/arm1176-runner/cell-client.c), with and without its local protocol,
executes five original accessors on two receivers, including the `CGRect`
return, without invoking a coder or drawing a board.

An [optional user-mode probe](../fixtures/arm1176-runner/) runs S5LBox's
ARM1176 interpreter in a CPL3 x86_64 process on Space. It executes four
unchanged `ZBCell` method bodies from the Sudoku 1.0.2 release: it reads and
writes the number and editable fields in a supplied cell. Its signed-byte
getter returns `0xffffff80` for `0x80`; its setter preserves the other three
bytes of the word. The same guest process implementation switches from A32 to
Thumb for `REV` and refuses a write into text, an out-of-range read and SVC.
The upstream VFP11 implementation also executes the width and height calculations
from `-[ZBBoardView drawRect:]` in that probe. It honors directed rounding and
routes floating-point memory operations through the same guest address checks.
This runs release arithmetic, not the drawing callback or the application's entry.

The release's unchanged `-[ZBCell hit]` also runs. The test binds one data
word, `_objc_msgSend`'s lazy pointer, to a Space-provided ARM implementation;
the original stub, class metadata, selector references and method bodies are
unchanged. The method increments an editable cell from 3 to 4, wraps 9 to 0,
and leaves a locked 6 unchanged. The same call fails with the pointer unbound;
a selector absent from the class also fails. The harness supplies the cell
and calls the method directly: this is **not** app entry, a board or a tap.
The method vector supplies its own bindings and objects. It does not resolve
the imports of the release executable used by ordinary `darwinrun Sudoku`.

[Linux binfmt_misc](https://docs.kernel.org/admin-guide/binfmt-misc.html)
selects an executable handler; [QEMU user mode](https://www.qemu.org/docs/master/user/main.html)
separates instruction execution from syscall conversion. On Windows on Arm,
[Prism](https://learn.microsoft.com/en-us/windows/arm/apps-on-arm-x86-emulation)
translates CPU instructions; [WOW64](https://learn.microsoft.com/en-us/windows/win32/winprog64/wow64-implementation-details)
also converts 32-bit call arguments where needed. Space doesn't need either
a whole guest OS or a shared foreign syscall table: its existing personalities
own argument layout, error conventions and capability-checked service calls.

The separately imported [initial Linux framebuffer profile](plans/2026-10-24-linux-framebuffer-app.md)
now runs the original pinned fbv BMP viewer against an explicitly owned native
canvas:22 original activations,88 separately counted syscall/failure controls,
exact pixels and21 resource cycles. Ordinary CLI images import only the optional
private device contract; they acquire no display implementation or authority.
The profile admits one completed mapping per sole-process lease and publishes
on checked stopped unmap. Interactive input, remapping/aliases, X11 and FLTK
remain open. Neither private adapter is an isolated SCI service.

## ReactOS / NT layering (research takeaway)

On real Windows / ReactOS:

- Win32 is **not** the kernel ABI.
- User-mode Native API lives in `ntdll` (`Nt*` / `Zw*`) and enters `ntoskrnl`.
- Win32 subsystem pieces (`CSRSS`, `kernel32`, …) sit **above** the Native API.

So a honest Space Windows personality is **not** “implement Win32 in the
kernel.” It is a thin translator, same idea as `linux.in` → `posix.in`.

## What Space implements

| Personality | Entry | Maps onto |
|-------------|-------|-----------|
| Linux / POSIX | `linux.in` / `posix.in` | VFS, process, serial |
| Darwin | `darwin.in`, `darwin-mach.in` | BSD subset → VFS/process; separate CPL3 Mach message fixture |
| Windows (NT-shaped subset) | `windows.in` | handle table → VFS/serial/process; bounded PE imports, no CSRSS |

Linux syscall79 `getcwd` returns bytes including NUL, with `-34` for insufficient capacity and `-14` for a null destination. The Darwin Space-local adapter retains its pointer/zero return convention.

Windows call numbers are **Space-local**, not real NT syscall numbers:

1. `WriteFile` / NtWriteFile — stdout/stderr → serial; files → VFS
2. `GetCurrentProcessId` → `current-task`
3. `ExitProcess` — demo status only (no halt)
4. `CreateFileA` — `vfs-open` (access 0=read, 1=write/create)
5. `ReadFile` — `vfs-read`
6. `CloseHandle` — free handle + `vfs-close`
7. `GetFileSize` — VFS/stat path size
8. `Sleep` — small pause loop (shell path cannot `thr-yield`)
9. `GetCurrentThreadId` → `current-task`
10. `DeleteFileA` — `fs-delete` / volume RPC
11. `SetFilePointer` — `vfs-lseek(vfd, off, whence)` (0=SET); Space-local full `Int` position on success, `-1` with paired error/status on failure (not the Win32 low-DWORD/high-pointer ABI)
12. `GetStdHandle` — `-10`→0 stdin, `-11`→1 stdout, `-12`→2 stderr
13. `MoveFileA` — `fs-rename`; return 1/0
14. `FlushFileBuffers` — no-op success (1) for open handle
15. `CreateDirectoryA` — `fs-mkdir`; return 1/0
16. `RemoveDirectoryA` — `fs-rmdir`; return 1/0
17. `GetLastError` — `win-last-error` global (2=ENOENT-style, 6=invalid handle)
18. `SetLastError` — set `win-last-error` from `a0`
19. `VirtualAlloc` — `posix-sys-mmap`; preferred addr ignored
20. `VirtualFree` — `posix-sys-munmap` stand-in; return 1/0
21. `CreateProcessA` — `proc-spawn-sci` on path; typed table handle (type process) or 0
22. `WaitForSingleObject` — type process only → `proc-wait`
23. `GetCommandLineA` — static cstr `"space-windows"`
24. `WriteConsoleA` — alias `WriteFile` on handles 1/2
25. `GetModuleFileNameA` — copy `"space.exe"` into buf; return len
26. `HeapAlloc` — `alloc(size)` zeroed; heap handle/flags ignored
27. `HeapFree` — return 1 (bump heap: no real free)
28. `CopyFileA` — `fs-read-file` src + `fs-write-file` dst; return 1/0
29. `GetEnvironmentVariableA` — `PATH` → `"/"`, else empty; return len
30. `OutputDebugStringA` — `serial-write-cstr`

Typed handle table: max 16 slots, 16-byte records (`type` + `value`).
Types: `0=free`, `1=console`, `2=file`, `3=process`.
Slots 1/2 reserved console (value 1/2); 3..15 hold file `vfd` or process `pid`.
All handles (file + process) are table indices 1..15 — no `100+pid` fakes.

**Honest limit:** no full Win32, general DLL loading, CSRSS, or real NT objects.
The bounded PE fixture path is described below.
Shell command `windows` runs `win-demo`.

## Darwin / XNU layering (research takeaway)

Darwin kernel = **Mach** + **BSD**. Userland OS personality for files/process is
mostly **BSD syscalls** (`syscalls.master`), not raw Mach IPC. Mach is for ports,
tasks, and VM; BSD supplies process model, VFS, networking, POSIX-ish APIs.

Space Darwin personality follows that split:

- Implement a **BSD-shaped** call surface first (not full XNU).
- Keep **Mach** as explicit stubs (`task_self` → 1, `mach_msg` → -1) until a real
  port/message fabric exists. The raw `mach_msg` stub returns -1; the public
  dispatcher normalizes this unspecified backend error to EINVAL (-22).
- Darwin `wait4=7`, `recvfrom=29`, and `lseek=199` agree with ravynOS's
  [XNU syscall table](https://github.com/ravynsoft/ravynos/blob/darwin/Kernel/xnu/bsd/kern/syscalls.master).
- The `.in` dispatcher accepts bare BSD numbers and x86_64 Unix-class numbers
  (`0x2000000 | number`); other classes and tagged local shims return ENOSYS.
  This dispatcher is separate from the bounded hardware SYSCALL fixture path
  described below, which supplies Darwin carry/errno handling.
- Dispatch translates internal Linux-shaped errors to Darwin numbers in both
  the negative result and the errno slot (`ENOSYS=78`, not Linux's 38).
- `getcwd=192`, `getpagesize=276`, and the Mach/errno shims remain Space-local
  interfaces; they are not macOS binary ABI promises.

The separate high-address owned mapper also has a finite C-locale data profile:
`__DefaultRuneLocale` binds a private RO/NX guest object, and
`__CurrentRuneLocale` binds a read-only guest pointer to it. Cached classes/case
maps are pinned BSD-licensed Apple data, populated through the native owned VM
API. This is distinct from function capsules and the older image/heap symbol
policy. It does not provide locale mutation, multibyte conversion or a general
libSystem/dyld runtime. Original macOS jq remains refused before entry at the
next unavailable import,`____chkstk_darwin`. See the
[data ownership and executable evidence](plans/2026-10-25-darwin-data-imports.md).

BSD numbers used (Darwin where implemented; Space-local shims noted):

| # | call | maps to |
|---|------|---------|
| 1 | exit | status only (no kernel halt) |
| 2 | fork | `posix-sys-fork` (dispatch only; shell demo skips) |
| 3 / 4 | read / write | VFS + serial stdio |
| 5 / 6 | open / close | `vfs-open` / `vfs-close` |
| 7 | wait4 | `posix-sys-wait4` |
| 10 | unlink | `fs-delete` |
| 12 | chdir | `posix-sys-chdir` |
| 20 | getpid | `current-task` |
| 24 / 25 | getuid / geteuid | constant 0 |
| 29 | recvfrom | `sock-recvfrom` |
| 33 | access | `fs-stat` probe → 0 / ENOENT |
| 37 | kill | `proc-signal` |
| 41 | dup | clone vfs-fd-table entry |
| 42 | pipe | lite 4KB ring, max 4 pipes; vfs type=2 |
| 59 | execve | `posix-sys-execve` (dispatch only; shell demo skips) |
| 73 | munmap | `posix-sys-munmap` |
| 97 | socket | `sock-socket` (AF_INET; STREAM=1 DGRAM=2) |
| 98 | connect | `sock-connect` |
| 128 | rename | `fs-rename` |
| 133 | sendto | `sock-sendto` (a3=rip, port 0 demo) |
| 136 | mkdir | `fs-mkdir` |
| 137 | rmdir | `fs-rmdir` |
| 188 | stat | path `fs-stat` size into buf |
| 189 | fstat | VFS path + `fs-stat` size into buf |
| 192 | getcwd | `posix-sys-getcwd` (Space-doc'd; FreeBSD 326) |
| 197 | mmap | `posix-sys-mmap` (a0 addr a1 len a2 prot; anon) |
| 199 | lseek | `vfs-lseek` |
| 220 | getattrlist | Canonical `ATTR_CMN_FULLPATH`, returned attribute sets and volume attribute discovery |
| 0x1000 | mach task_self | constant 1 |
| 0x1001 | mach_msg | raw stub -1; dispatch -22 / EINVAL |

Checks: `scripts/check-darwin-personality.sh`, `scripts/check-windows-personality.sh`.

Source review and acceptance checks: [ravynOS Darwin reference](ravynos-darwin-review.md).
For user-space frameworks and the staged GUI path, see the
[Rosemary macOS reference](rosemary-macos-reference.md).

## Darwin user-mode message and filesystem fixture

The x86-64 console, linked application and child `SYSCALL` handlers share the [72-byte supervisor frame](../components/core/domain.in). `view64` checks its layout at compile time. It does not validate guest addresses. Each handler still checks the caller's grants and translates guest buffers before use. The [Mach client](../fixtures/darwin-mach-client.asm) tests the distinction between an unknown BSD call (carry set, errno 78) and an unknown Mach call (carry clear, status 46) with the opposite carry value on entry.

`darwinmach` executes the [x86_64 client](../fixtures/darwin-mach-client.asm) from a boot-supplied 4 KiB Mach-O. The loader validates the single RX segment against guest VA `0x40000000`, not its physical location. The guest has a private RW/NX stack, runs at CPL3 with IOPL 0, and uses `SYSCALL`. Its entry argument is a task-local send name or zero, **not** Apple's process entry stack. The kernel-linked adapter handles four calls:

- `mach_reply_port` allocates one receive name per activation. Legacy `mach_msg_trap` accepts one combined send/receive with a 28-byte inline echo request and a send-once reply disposition. The adapter checks a capability targeting the Space channel, echoes the payload synchronously, and packs the reply and format-0 trailer. This is not separate sender/receiver scheduling, general right transfer, or MIG.
- Unix `getattrlist` (220) checks a separate storage-realm grant before lookup. Only the private stack supplies user buffers; the adapter uses the synchronous RAM filesystem. The volume advertises `FULLPATH`; the translator walks existing components, returns a relative `attrreference_t`, and does not claim SpaciousFS implements Darwin attributes natively. Unix `exit` resumes the caller. BSD errors use carry and positive errno; Mach returns its own errors.

`scripts/check-foreign-syscalls.sh` runs the same binary in two domains twice. The client checks the granted reply and resolves `/.` to `/`; the other domain tries the same numeric port and filesystem request and checks `MACH_SEND_INVALID_DEST` and `EACCES`. Private stacks are cleared and grants detached after exit. The fixture reuses the two domains, mappings and supervisor-owned service grants; it does not implement general task teardown or preemption. `scripts/check-darwin-attributes.py --in <compiler>` also checks packed results, truncation and a bundle resource against the real translator under QEMU.

The [HakiOS contract review](hakios-personality-contracts.md) identifies the next boundaries: general Mach-O process loading and linking, platform-specific runtimes, then a real UIKit or AppKit window and input event. Neither this fixture nor the trusted path below launches an Apple app.

### Mach rights in a linked x86_64 process

`darwinrun` opens a fresh Mach namespace immediately before CPL3 entry. The
standalone demo uses the same receive-name allocator but its service grant does
not carry over. Only the active domain can use a name. All rights expire when
entry returns, even though `darwinrun` reuses the underlying domain.

* `task_self_trap` and `host_self_trap` return send rights, adding a user
  reference to the same name on repeated acquisition. `pid_for_task` with the
  task right copies out this launch's BSD PID; another name returns failure and
  writes −1. Space refuses an invalid output mapping with `KERN_INVALID_ADDRESS`.
* `thread_self_trap` (27) takes a send reference for the main execution context
  inside the active domain. The native dispatch worker gets `MACH_PORT_NULL`,
  not the main thread's name. The last drop retires the name; another call on
  main acquires a fresh name. No thread-control operations are exposed.
* `mach_reply_port` allocates up to four distinct receive rights. Legacy
  `mach_msg_trap` supports bounded combined send/receive. A host page-size
  request (MIG 202) reports the linked mapper's page size. Task RPC 3201 queries
  the right type in that task's namespace; 3206 drops a send reference. The
  final drop invalidates that name. These requests require a live
  receive right and check guest mappings before writing an SDK-format reply.
* Host RPC 206 for `SYSTEM_CLOCK` returns one send descriptor when the realm
  grants timer access. Clock RPC 1000 returns Space PIT uptime in seconds and
  nanoseconds, with 10 ms resolution. These are read-only rights; no calendar,
  alarm, control or generic port-transfer service is exposed.
* Task RPC 3204 allocates from the same four receive slots as `mach_reply_port`.
  Task RPCs 3418/3419 create and destroy up to two activation-owned counting
  semaphores. Signal and immediate acquisition update the count. An empty
  zero-duration timed wait expires; a wait that would block is unsupported.
  Dropping a send name is not destruction. Teardown reclaims both objects and
  names. [ARM SDK and CRT controls](../fixtures/arm1176-runner/README.md#mach-initialization-activation-rights-and-page-geometry).
* These rights give no access to host control, other tasks, the fixture's echo
  channel, or a service registry. No general message queue, transfer of port
  rights, bootstrap port, worker thread port or per-thread MIG cache is implemented.

The [SDK-compiled client](../fixtures/darwin-mach-ports/client.c) consumes the
rights and passes its still-live names to the next launch to test revocation.
Run `bash fixtures/darwin-mach-ports/check.sh MacOSX10.12.sdk kernel.bin libsystem.bin OUT`.
On macOS, replace `MacOSX10.12.sdk` with `--apple` to use the installed SDK,
Apple Clang and Apple `ld` with the same x86_64 deployment target. Both routes
run the binaries inside Space in QEMU.

The [fixup decoder](../components/darwin/darwin-linked-bind.in) requires an explicit
`DONE` inside each nonempty rebase stream. Apple `ld` 27200 produced a worker with
eight bytes of rebase operations and no terminator. Space refused it before
entry. With `-data_const`, that linker separates constant data and emits a
terminated stream for this worker while retaining lazy imports. LLD 19 also
includes `DONE`. The fixture varies only the declared
length: excluding the terminator must fail even with a zero immediately after
the stream, while including it must let the worker exit 71.

The [XNU trap table](https://github.com/apple-oss-distributions/xnu/blob/2ee652fd67a310799da1581a85d9d5c3bd0978d2/osfmk/kern/syscall_sw.c),
[host protocol](https://github.com/apple-oss-distributions/xnu/blob/2ee652fd67a310799da1581a85d9d5c3bd0978d2/osfmk/mach/mach_host.defs)
and [port protocol](https://github.com/apple-oss-distributions/xnu/blob/2ee652fd67a310799da1581a85d9d5c3bd0978d2/osfmk/mach/mach_port.defs)
define the trap numbers and message operations, not the numeric names Space issues.

## Linux console boot profile

`kernel/linux-console.in` starts one Linux x86-64 executable from boot record
46. It uses minimal Space initialization, not the desktop shell. QEMU ran
unmodified `cat`, `wc`, `hexdump` and `rev` from [asm-coreutils](https://github.com/whysafe/asm-coreutils/tree/0bd0723bd203153110601e04e01cccffd67db794)
twice each with different serial input. The check compares each packed
executable byte for byte, then checks exact guest output and exit status.
It also rejects truncated, writable-executable and overlapping loads and an
entry outside executable text before the first launch.

Set `IN` to the source-built compiler, `UTILS` to that upstream checkout and
`BUILD_DIR` to a scratch directory. Build only the upstream binaries on the
host. The check runs them exclusively in QEMU.

```sh
mkdir -p "$BUILD_DIR"
make -C "$UTILS" all
nasm -f bin boot/multiboot.asm -o "$BUILD_DIR/trampoline.bin"
"$IN" compile --path kernel/linux-console.in --entry linux-console-entry \
  --emit boot --trampoline "$BUILD_DIR/trampoline.bin" --target native \
  --target-triple x86_64-unknown-none --linkage static-lib --out "$BUILD_DIR/linux.bin"
python3 scripts/check-linux-console.py --kernel "$BUILD_DIR/linux.bin" \
  --bin-dir "$UTILS/bin" --build-dir "$BUILD_DIR"
```

The personality accepts static `ET_EXEC` with up to 16 program headers:
page-disjoint `PT_LOAD` segments in contiguous page order starting at
`0x400000`, ending by `0x500000`, and optional non-executable `GNU_STACK`.
The entry must be in file-backed RX text. All RW segments follow R/RX pages.
Space maps private backing, a 4 KiB stack and a preallocated 128 KiB heap.
`brk` tracks the usable range for syscall buffers, not a hardware guard.
The initial stack supplies `/bin/guest` as the only argument, no environment
and `AT_NULL`. The only other calls are stdin read, stdout/stderr write,
character-device `fstat`, exit and exit_group. No file access or linker.

The profile grants serial only. Ctrl-D ends input. On a clean exit after
EOF, Space removes the grant, wipes the stack, restores writable segments,
zeros BSS and heap, and reuses the domain. This proves serial interaction,
not window focus, desktop launch or general Linux compatibility.

## Linux terminal boot profile

`kernel/linux-terminal.in` uses the same ELF loader and syscall buffer checks
with a single Space terminal instead of serial stdio. The adapter holds the
input and display grant for terminal slot zero. It checks the calling domain,
main context and slot capability on each stdio call. The guest gets no raw
device grant. The adapter revokes its capability when the session ends.

Use the compiler, upstream checkout and trampoline from the serial check:

```sh
"$IN" compile --path kernel/linux-terminal.in --entry linux-terminal-entry \
  --emit boot --trampoline "$BUILD_DIR/trampoline.bin" --target native \
  --target-triple x86_64-unknown-none --linkage static-lib --out "$BUILD_DIR/terminal.bin"
python3 scripts/check-foreign-terminal.py --kernel "$BUILD_DIR/terminal.bin" \
  --rev "$UTILS/bin/rev" --build-dir "$BUILD_DIR/window"
python3 scripts/check-foreign-terminal.py --kernel "$BUILD_DIR/terminal.bin" \
  --wc "$UTILS/bin/wc" --build-dir "$BUILD_DIR/counts"
```

QEMU sends PS/2 keys through the launcher, minimizes the window by pointer,
types while hidden and restores it from the taskbar. Only focused input reaches
the guest. The `rev` check compares framebuffer cells for `abc` → `cba` and,
after Ctrl-D and Enter, `fetch` → `hctef`. The `wc` check verifies one line,
two words and five bytes for `1 25` followed by Return. After relaunch,
`2 3` and `6` on separate lines yield two lines, three words and six bytes.
Both programs exit twice with status zero. Enter starts fresh guest memory
while keeping the terminal history.

This dedicated boot profile polls the seat during blocking reads and between
launches. It supports printable ASCII, Backspace, Return and Ctrl-D, with a
79-character input limit. Ctrl-D submits pending text or signals EOF on an
empty line. It does not provide a shell, PTY, concurrent windows for other
guests or launch from the standard desktop.

## Windows terminal boot profile

`kernel/windows-terminal.in` runs an independently compiled Win64 program in
the same focused terminal. The test uses [Distinct Numbers](https://github.com/skeeto/scratch/blob/ffe8e8cc0748feaeb40303f5427ea36dbc9d32bb/misc/cses-distinct.c)
from `skeeto/scratch`, without source changes. Set `DISTINCT` to that C file
and use the source-built compiler and trampoline from the Linux console check.
The import library describes the ABI only. The guest calls the user-mode
adapters in `services/windows-console.asm`, never host code.

```sh
echo "fc3d06d029959583e91c46526d0f2079f5ef55ffafbbe8330f690e56f52f1425  $DISTINCT" | sha256sum -c -
printf '%s\n' 'LIBRARY KERNEL32.dll' EXPORTS GetStdHandle ReadFile WriteFile ExitProcess > "$BUILD_DIR/k.def"
llvm-dlltool-19 -m i386:x86-64 -d "$BUILD_DIR/k.def" -l "$BUILD_DIR/k.lib"
clang-19 -target x86_64-pc-windows-msvc -O2 -ffreestanding -c "$DISTINCT" -o "$BUILD_DIR/app.obj"
lld-link-19 /entry:mainCRTStartup /subsystem:console /nodefaultlib /fixed /timestamp:0 \
  /out:"$BUILD_DIR/app.exe" "$BUILD_DIR/app.obj" "$BUILD_DIR/k.lib"
"$IN" compile --path kernel/windows-terminal.in --entry windows-terminal-entry \
  --emit boot --trampoline "$BUILD_DIR/trampoline.bin" --target native \
  --target-triple x86_64-unknown-none --linkage static-lib --out "$BUILD_DIR/win.bin"
python3 scripts/check-foreign-terminal.py --kernel "$BUILD_DIR/win.bin" \
  --distinct "$BUILD_DIR/app.exe" --build-dir "$BUILD_DIR/windows"
```

The personality accepts a fixed x64 PE32+ console image at `0x140000000`,
up to 32 MiB mapped, with contiguous RX code, read-only imports/data and
zero-initialized RW data. Only the import and IAT directories are supported.
It checks names against the four `KERNEL32.dll` exports above, binds a private
copy and maps the adapter RX. The guest gets a 4 KiB stack. The personality
checks direction, descriptor and buffer extent before terminal I/O. No CRT,
relocations, general DLL loading, GUI APIs or Windows process environment.

The program expects one complete line: a count followed by that many positive
integers. In QEMU, `3 2 2 5` produced `2`. After Enter relaunched the program,
`3 2 3 5` produced `3`, including the two values seen before exit. Both runs
exited with status zero. The check compares framebuffer glyphs, exercises
launcher and minimized-window input exclusion, and rejects nonzero record
flags, truncation, invalid entry, writable code, overlap and bad imports.

## Trusted Mach-O fixture path

`darwinmacho` validates and invokes a boot-injected thin x86_64 Mach-O image at
`0x2f0000`. `components/darwin/darwin-macho.in` accepts only MH_EXECUTE/subtype 3,
MH_NOUNDEFS, exactly one RX LC_SEGMENT_64 with no sections, and one LC_MAIN.
The segment must already reside at its declared address, be entirely file-backed,
and contain the entry after the commands. Command bounds and all 64-bit ranges
are checked before invocation; unsupported commands, dyld, PIE, BSS and imports
are rejected. The caller must supply a readable image buffer.

This is a trusted fixture executed as a returning function at CPL0, using Space's
existing identity map. It does not implement macOS process startup, syscalls,
isolation, dynamic linking, or execution of arbitrary applications.

Run `bash scripts/check-darwin-macho.sh` to assemble the checked-in fixture,
exercise malformed-image rejection under QEMU, and verify its return value 42.
Ordinary boot images report a missing fixture without modifying that region.

`linuxsyscall` validates one 4096-byte RX `PT_LOAD` at `0x2f0000` and enters
the ELF at CPL3. `foreign-console.in` reuses a user domain and private RW/NX stack
at `0x4f000000`. The aligned initial stack has no arguments or environment
and ends the auxiliary vector with `AT_NULL`. `write` (1) accepts stdout or
stderr and a buffer wholly inside either page. The translator checks the
active root-realm serial capability before I/O. `linuxsyscall stdin` also
allows `read` (0) on fd 0. The default command denies reads even with an
output grant. `exit` (60) and `exit_group`
(231) return the low status byte to the shell. Other calls return `-ENOSYS`.
The personality clears the stack and removes the grant after each run.

`scripts/check-foreign-syscalls.sh` runs the command twice. The guest checks
CPL3, stack state, register preservation and bad buffers, then writes from both
pages and exits 42. Without serial it must see `-EACCES` and exit 43. This
path does not cover general ELF execution, file I/O or local streams. Those
fixtures still run at CPL0, as does `darwinsyscall`, which uses Unix-class
numbers 0x2000004/0x2000001, image-bounded writes and carry plus positive errno.

`windowspe` validates a PE32+ console image with one fixed-address, file-backed
section, equal 512-byte file/section alignment, and named imports from
`KERNEL32.dll`: `WriteFile` and `ExitProcess`. `windowspe stdin` requires
exactly those imports plus `ReadFile`. Space rejects duplicates,
unknown names and mismatched tables before binding. The names select
Microsoft x64 adapters in [a guest RX page](../services/windows-console.asm)
at `0x281000`. The `WCON0002` tag identifies its layout, not its authority.
Without the adapter page, binding returns `-8` rather than using kernel code.
The runner restores the import table after each exit.

The PE and adapters run at CPL3. `WriteFile` accepts handles 1/2 and `ReadFile`
accepts handle 0. Both require null OVERLAPPED and write the count from
user mode to the caller's stack. The
shared console trap accepts only image or stack buffers and checks the active
serial grant. `ExitProcess` returns the low status byte. QEMU checks stack
alignment, CPL, nonvolatile registers, bad parameters and two launches each
with serial (42) and without (43). There is no general DLL loading, relocation,
TLS, exception handling, LastError or Windows process startup. `windowsfileio`
requires the full five-import set including `CreateFileA`, `ReadFile` and
`CloseHandle` and still executes its trusted fixture at CPL0.

Both `stdin` commands lend the synchronous serial shell's input to the guest
until exit. A nonempty read blocks for one raw COM1 byte. The entire requested
range must fit the writable stack page. The trap checks both the current
launch's input permission and the serial capability before consuming a byte.
The QEMU gate sends `m` and `z` on separate launches and checks for `M` then
`Z` from each guest, rejection of invalid handles and RX buffers, denied reads
without serial, and a working shell after exit. These are one-page test
programs. They demonstrate neither desktop focus nor ordinary Windows or
Linux application startup.

`linuxfileio`, `darwinfileio`, and `windowsfileio` run read-only file fixtures.
They seed `foreign-read.txt` on RAM SpaciousFS and exercise actual Linux
open/read/close syscalls 2/0/3, Darwin Unix-class calls 0x2000005/0x2000003/0x2000006,
or the three Windows file imports. The return and exit fixtures use `lseek`
on Linux (8) and Darwin (0x20000c7). Darwin sets carry and returns a positive
errno on failure, and clears carry on success. The trusted CPL0 runner requires the storage grant
before checking ownership. SET, CUR and END use the RAM SpaciousFS cursor;
an invalid origin or negative result returns `EINVAL` without moving it.
The fixtures seek to byte 9 and verify the remaining 18 bytes after both
errors. This does not add file access to the CPL3 console path.
The Linux return fixture also uses
`openat` (257) with `AT_FDCWD` (-100) and the same storage grant. Other
directory descriptors return `EBADF`. Unix opens accept flags 0 only. `CreateFileA`
accepts GENERIC_READ, FILE_SHARE_READ, null security attributes, OPEN_EXISTING,
FILE_ATTRIBUTE_NORMAL, and null template only. Other arguments fail without
backend access. `ReadFile` requires an image-owned byte-count pointer and null
OVERLAPPED, returns BOOL plus bytes read, and succeeds with zero bytes at EOF.

Paths must terminate within the image and 256 bytes; transfers stay inside the
image and at most 4096 bytes. A caller-supplied storage capability is required.
Each execution owns only descriptors it opened; read/close cannot use another
execution's or the kernel's handles. All owned descriptors are closed on return
or exit. The fixtures keep kernel fd 3 open, probe its protection, exhaust the
remaining 12 slots, then exit without closing them. Tests first run without a
storage grant, then with one, and repeat to verify cleanup and import restoration.
Linux and Darwin return variants check the same cleanup when the entry returns normally.
Asynchronous volume RPC and direct NVMe SpaciousFS are rejected by this runner,
which disables interrupts. Fixture commands require a fresh descriptor table.
Existing VFS path copies use the bump allocator; descriptor cleanup does not
reclaim those allocations.

Linux `lseek=8` and Darwin Unix-class `lseek=199` now seek only execution-owned
regular-file descriptors with a storage grant. SET/CUR/END use VFS offsets;
invalid whence, negative targets and host/closed descriptors are refused. The
file fixtures check tail reads, read advancement and rewind on both ABIs.
Windows fixtures additionally check a boundary-crossing output-count pointer
refuses without consuming data, and zero-byte read success preserves position.

File writes, process isolation and general Windows
path/sharing semantics remain unsupported.

Run `bash scripts/check-foreign-syscalls.sh` (also included in personality gates).
It checks 13 malformed/valid ELF scenarios, 15 PE scenarios, error conventions,
exact output, exit status 42, and shell resumption for serial and file fixtures
on all three ABIs, plus eight malformed/valid PE file-import cases. The
separate Mach-O gate covers 22 validation scenarios. Use `INAUGURATION_DIR` to
select a different compiler checkout. Investigation also found and fixed a
generic reassigned-binding constant-propagation bug in the sibling compiler;
the fixture dispatcher compares ABI numbers directly without mutable aliases.

### Personality mapping lifetime

The trusted POSIX compatibility allocator tracks at most 64 live mapping intervals.
Mappings are page-aligned private eager snapshots; address hints are ignored.
Flags 0 (legacy private), 2 (private), and 34 (private anonymous) are accepted;
shared/fixed and other flags are rejected. Protection 0 is the existing Windows
compatibility request and 3 requests read/write; other protections are rejected.
These are allocator records, not page-table protection or per-process isolation.
File snapshots require a valid descriptor and a nonnegative page-aligned offset.
Anonymous requests use descriptor -1 and offset 0.

Unmap requires a positive page-aligned address and positive length (rounded up),
and the entire range must still belong to live mapping records. Partial unmap
splits records when capacity permits; invalid, duplicate, overflowing, or exhausted
requests fail before heap, record, or frame-list changes. Released pages can be
reused by the frame allocator; the bump heap does not shrink. Windows stand-ins
translate allocation/unmap failures to zero and LastError rather than reporting
success. This does not implement Windows MEM_RELEASE or full POSIX VM semantics.
