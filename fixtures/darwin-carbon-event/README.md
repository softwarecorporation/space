# Process-local Carbon hot-key event

`event.macho` is an x86_64 C client built against the macOS 10.12 SDK. It
constructs a `kEventHotKeyPressed` event and reads its `EventHotKeyID` direct
object the way a hot-key handler would. It does not register a shortcut,
receive keyboard input, run an event loop, or launch Spectacle.

With no arguments, success prints `Carbon event: PASS` plus LF and exits 0.
A failed assertion returns silently; its exit code identifies the check in
[event.c](event.c). The client checks class/kind, exact and wildcard reads,
size-only discovery, a missing name, an uncoercible type, and replacement of
the value independently of the caller's storage. It drops the original Create
reference and reads the retained event after creating and releasing 1,024
other events; at most two events are live at once.

For a short buffer, the client offers four bytes of an eight-byte object and
checks that the other four remain untouched. On success it checks the copied
signature and the reported parameter size. `CarbonEventsCore.h` documents the
buffer bound and actual-size output, not a specific short-buffer error code;
the client does not interpret output parameters after an error.

## Rebuild and inspect

Use Clang/LLD 19.1.7 and the [AppKit sparse SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repo root:

```bash
work=.amp/in/orb-backup/apple-cli
git -C "$work/apple-sdks" sparse-checkout add MacOSX10.12.sdk/System/Library/Frameworks/Carbon.framework
bash fixtures/darwin-carbon-event/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/carbon-event"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/carbon-event/event.macho"
```

The script compares the result byte-for-byte with the included image (13,008
bytes; SHA-256 `3ca11f71415e668af01b501982eb56c9c0bb19b6bc9caf492363425e05b56743`).
Its only dylib dependencies, in load-command order, are:

1. `/System/Library/Frameworks/Carbon.framework/Versions/A/Carbon` — all
   seven event functions bind to the umbrella, not directly to HIToolbox.
2. `/usr/lib/libSystem.B.dylib` — `_puts` and `dyld_stub_binder`.

The SDK headers and link stubs are build inputs only.

## Worker handoff and concurrent events

[`worker-event.macho`](worker-event.macho) takes no arguments. Main creates an
event; a default global dispatch worker retains it and acknowledges the retain
before main releases its reference. Each thread then creates, fills, checks and
releases 512 events of its own. The payload identifies its thread and iteration.
Every 32nd iteration the two events must coexist before either thread reads its
payload. Neither thread mutates an event owned by the other. After its loop the
worker verifies the original event's class, kind and payload and drops the last
reference. An inline callback fails the thread-local `errno` address check.

Success prints only `Carbon worker event: PASS` plus LF and exits 0. Using the
same SDK and tools as above, rebuild and verify the bytes, both dylib load
commands, and every undefined symbol:

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-carbon-event/rebuild-worker-event.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/worker-event"
```

## System-wide symbolic shortcuts

The macOS 10.12 SDK's `HIToolbox.framework/Headers/CarbonEvents.h` defines
`CopySymbolicHotKeys` as the contents of the Keyboard preferences pane, not
customized application command keys. Each configured shortcut contributes a
dictionary with a virtual keycode, modifiers and an enabled flag; the caller
owns the array. An empty array means there are **no configured entries**, not
merely that no shortcuts are enabled.

Space exposes no such Keyboard settings service to Darwin. The Carbon event
pool contains process-local events, not registrations. Guest CFPreferences
stages Boolean, string and data values for the current activation and has no
system settings backend. The native shell owns its shortcuts; even the
[Darwin modal seat loan](../../docs/compositor-client-split.md#cpl3-darwin-loans-bounded-pixels-or-a-focused-modal)
delivers only focused input, not the shell's bindings. The query therefore
returns a new, empty CFArray via the selected guest CoreFoundation. It makes
no input request, even when a caller holds no seat grant.

[`symbolic.macho`](symbolic.macho) keeps a private hot-key event live during
enumeration, checks the result's CF type and count, then takes a second
retain. With the remaining CF slots occupied by CFData, dropping one retain
must leave the result readable and a new copy must return `memFullErr` and
clear the output. Dropping the last retain must permit 512 subsequent
copy/release pairs without releasing any CFData. A NULL output returns
`paramErr`. If the selected CF constructor is unavailable, the guest returns
`unimpErr` with a NULL result instead of inventing an object.

The same client pushes all three shortcut modes, removes a request from the
middle, and verifies that a stale token cannot remove its replacement. The
six request slots belong to this guest. Its requested mode has no effect on
the native keyboard, including when the requested mode is all-disabled.

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-carbon-event/rebuild-symbolic.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/carbon-symbolic"
```

The rebuild checks identical bytes and each binding: CoreFoundation is
ordinal 1, Carbon ordinal 2, and libSystem ordinal 3. Package the executable
as kind 20, libSystem as 21, CoreFoundation as 29 and Carbon as 30. Run
`darwinrun symbolic` twice; each run must print `Carbon symbolic hot keys: PASS`
and exit 0. For the dependency control, change only the `_CFArrayCreate`
export name in a copy of provider 29 (the client doesn't import it directly).
`darwinrun symbolic no-constructor` must then print
`Carbon symbolic hot keys: no CF constructor` and exit 0. Neither case opens
a window or delivers a keystroke to the application.

## Synchronous local dispatch

[`target.c`](target.c) installs an `OSStatus (EventHandlerCallRef, EventRef,
void *)` callback on the application target using the SDK macro, including
the optional NULL output handle. It sends a guest-created event and reads
`kEventParamDirectObject` as `typeEventHotKeyID` inside the callback. The
test checks the callback's context, key ID and return status. No key is
registered or pressed.

The application and dispatcher are distinct local targets. An explicit send
visits matching handlers on the addressed target, newest first. The fixture
checks copied class/kind filters, automatic fallthrough, `CallNextEventHandler`
for the current event, self-removal followed by slot reuse, a nested send to
the other target, a stale call and handler reference, registry exhaustion
and recovery. The target registry shares the existing guest-private Carbon
page; it fits five handlers with up to four event types each. As the SDK
marks the target APIs not thread-safe, Space confines them to main. A real
dispatch worker checks denial while the existing event-value operations
remain available to workers.

This is direct delivery only: no event queue, toolbox routing to windows,
keyboard monitoring or seat grant.

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-carbon-event/rebuild-target.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/carbon-target"
```

The rebuild checks the image bytes, its two library dependencies and its
undefined symbols. Package `target.macho` as kind 20, libSystem as 21, and
Carbon as 30. Run `darwinrun targets` twice; both runs must print
`Carbon local target dispatch: PASS` and exit 0.

## Global shortcut registration

`RegisterEventHotKey` asks for a **global** subscription. The Darwin surface
loan exposes only focused seat frames; Space has no global-shortcut service
or grant to bind here. A well-formed call therefore returns CarbonCore's
`kEACCESErr` (−3212, permission denied) and clears the output. This is a
Space translation, not a duplicate binding (`eventHotKeyExistsErr`). There
is no registration table, key interception or event synthesis. A real
registration would require a separately authorized service.

On main, the application and dispatcher are valid targets. Both no options
and exclusive are understood. Space's keyboard has 128 virtual key codes;
the Carbon modifier bits are 8–17 (including zero modifiers). An unknown
option, key or modifier, foreign/null target, null output or worker call
returns `paramErr`; a supplied output is cleared. `UnregisterEventHotKey`
returns `paramErr` for any reference, including NULL: none was issued.

[Spectacle 1.2's manager](https://github.com/eczarny/spectacle/blob/eacf5bb6499257c83e03f51660f38106af8ee914/Spectacle/Sources/SpectacleShortcutManager.m#L168-L208)
uses the dispatcher, no options and an output reference. On error it copies
a cleared shortcut rather than adopting the output, and skips unregister
when the holder has no reference. [`hotkey.c`](hotkey.c) exercises this
caller pattern, invalid inputs, repeated and exclusive requests, foreign
tokens, and worker denial. The checked sequence is plain → `--modal` → plain:
the seat query must change from `EACCES` to a positive generation and back,
while global registration remains denied. This is an SDK client, not a
launch of Spectacle. Rebuild it with `rebuild-target.sh` above.

The kind-30 `HOT1` image uses the existing split-provider link: a second RX
page at `0x50181000`, not at the private Carbon event pool (`0x5000a000`).
The primary 22-row directory, `EVT5` worker tag and `TIS1` object offsets
are unchanged; the marker at `0x128` precedes two additional name/stub rows.
Its bytes must span exactly two pages. One-page legacy images continue to
serve their existing imports; they cannot bind these two functions.
