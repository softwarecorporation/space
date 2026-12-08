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
The final callback **exits the process**. Returning from both notifications
without exiting reaches the unsupported event loop and stops with 127.

The optional third argument to `rebuild.sh` selects an archive variant; all
use the same executable:

| Variant | Expected result |
| --- | --- |
| `renumbered` | Same launch with different UIDs, explicit child/owner arrays, and an unreferenced row. |
| `other-object` | A second owned object is a menu. Exit 127 before `launch: init`. |
| `other-outlet` | A second live outlet requires `mainMenu`. Exit 127 before `launch: init`. |

This is a generated **delegate-only** binary keyed archive, not an Interface
Builder release nib or a build of Spectacle. The startup profile accepts a
cold `NSApplication` main-context launch, one executable-defined delegate,
and a root or `Base.lproj` nib resource. It rejects other principal classes,
control connections, extra live objects and unknown fields on the live graph.
Each file is limited to 24 KiB. The Info.plist reader accepts plain ASCII XML
with string, boolean and string-array values, not binary plists or arbitrary
XML. This probe does not exercise windows, input or event-loop execution.
