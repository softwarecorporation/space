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

The Space QEMU gate runs `check`, `open`, then `check` in one boot. The
Space-only `open` case constructs a file URL for `/dev/null/SpaceWorkspaceProbe`
(no network or existing file), writes `NSWorkspace: sending openURL:` just
before the send, and expects the guest to exit 127 without returning. Neither
YES nor NO is an acceptable return. The final `check` must succeed again.

## Rebuild

Use Clang/LLD 19.1.7 and the [pinned macOS 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/workspace-fixture/rebuild
bash fixtures/darwin-workspace/rebuild.sh "$sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/workspace.macho"
```

The rebuild compares the result byte-for-byte with the supplied executable.
