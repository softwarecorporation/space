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

## Rebuild

Use Clang/LLD 19.1.7 and the [pinned macOS 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/workspace-fixture/rebuild
bash fixtures/darwin-workspace/rebuild.sh "$sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/workspace.macho"
```

The rebuild compares the result byte-for-byte with the supplied executable.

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
