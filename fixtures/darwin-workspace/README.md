# NSWorkspace notification delivery

`workspace.macho` is an x86_64 Objective-C client linked against the macOS
10.12 SDK. On a Mac, run **only** `./workspace.macho check`. Success prints
`NSWorkspace: PASS` and exits 0. This mode never sends `openURL:`.

The client looks up the shared workspace and its notification center twice,
then registers one selector on the workspace center. It posts the same name
and sender on the default and workspace centers. Only the workspace post
must invoke the selector, exactly once, with the registered receiver, name
and sender. Posting again after `removeObserver:` must not invoke it. These
are client-posted notifications, not operating-system workspace events.

The Space QEMU gate runs `check`, `open`, `reenter`, then `check` in one boot. The
Space-only `open` case constructs a file URL for `/dev/null/SpaceWorkspaceProbe`
(no network or existing file), writes `NSWorkspace: sending openURL:` just
before the send, and expects the guest to exit 127 without returning. In
`reenter`, the client installs a `+new` method on the notification center's
metaclass. The first constructor asks for the workspace center again and
registers an observer on the nested result. The outer call must return that
same center with the observer still registered. The final `check` starts fresh.

## Frontmost application (Space only)

`frontmost.macho` asks the shared workspace for its frontmost application.
On main, this is `nil` unless the current activation has a focused surface
and an input grant. There is no global application list. With a granted seat,
the result is `[NSRunningApplication currentApplication]`; its process ID is
the activation PID, and its bundle identifier comes from the main bundle, not
the shell alias. The bundled client checks that `bundleURL.path` is
`/Applications/Probe.app`; the standalone client requires a nil URL.
AppKit remains non-executable on a dispatch worker. The separate
[worker client](../darwin-webview/xml-worker.m) exercises the Foundation
identity methods without a seat and checks that unrelated PIDs return nil.

Run the two QEMU boots against the same provider set as the release:

```sh
python3 fixtures/darwin-workspace/check-frontmost.py "$KERNEL_BIN" "$BUILD_DIR" \
  "$BUILD_DIR/appkit.bin" "$BUILD_DIR/workspace-frontmost"
```

Each boot checks a plain launch, a surface without a seat, and a focused
modal loan. The client checks the PID against `getpid()`, destroys its surface,
and requires `nil` from the same workspace immediately after revocation. A
final plain launch checks that the grant does not leak. The standalone image
must return no bundle identifier; the bundled image must return the identifier
from the packaged LaunchProbe manifest. This fixture uses the Space loan ABI;
do not run it on macOS.

## Rebuild

Use Clang/LLD 19.1.7 and the [pinned macOS 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/workspace-fixture/rebuild
bash fixtures/darwin-workspace/rebuild.sh "$sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/workspace.macho"
```

The rebuild compares both results byte-for-byte with the supplied executables.

## Simultaneous first access (Linux x86_64 host)

Run from the repository root with a directory containing `appkit.bin` and
`foundation.bin` from `build_darwin_providers` in `scripts/darwin-providers.sh`:

```sh
f=fixtures/darwin-workspace
out=.amp/in/orb-backup/workspace-center-test
p=.amp/in/orb-backup/workspace-center-run/providers  # or your provider directory
mkdir -p "$out"
clang-19 -no-pie -fno-pie -pthread -O2 -Wall -Wextra -Werror \
  "$f/check-center.c" "$f/host-abi.S" \
  -Wl,--section-start=.test_activation=0x4ffff000,--section-start=.test_objc=0x50003000 \
  -o "$out/check-center"
timeout 10 "$out/check-center" "$p" race
timeout 10 "$out/check-center" "$p" nil
```

Both pthreads call the mapped AppKit `notificationCenter` method on its real
`sharedWorkspace`. The adapter intercepts `+[NSNotificationCenter new]` and
`release`; a barrier holds the second `new` until the first caller has returned.
In `race`, both allocations succeed. Only the second candidate must receive a
release, exactly once. In `nil`, the second allocation fails and no release is
due. In both cases both callers and a later lookup must return the first
candidate without a third allocation. These checks do not admit AppKit workers
in Space or test Foundation notification delivery; the SDK fixture tests delivery.
