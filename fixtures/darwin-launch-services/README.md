# LaunchServices URL queries

The `launch-services` cases in `scripts/check-foreign-syscalls.sh` run this
SDK-linked client as `Reader.app/Contents/MacOS/Reader`. They test the Space
guest namespace, not the host's installed applications or Finder labels.

With no registered document or scheme handlers, `LSCopyApplicationURLsForURL`
returns NULL for both a file and an HTTPS URL, as specified by `LSInfo.h`.
`LSCopyKindStringForURL` returns a caller-owned `Document` or `Folder`
string for a selected file or directory, despite reversed directory hints.
These English labels describe the node only; they do not imply a Spotlight
index, a content-type database or localization. The client retains and
releases more copies than fit in the guest object pool at once.

The unselected `Omitted` sibling returns `fnfErr` and HTTPS returns `paramErr`,
both with NULL output. A separate boot drops `--bundle-resource Data` and
checks that the same `Data` URL now returns `fnfErr` too.

Rebuild and compare the x86-64 PIE with Clang/LLD 19 and the
[macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check):

```sh
b=.amp/in/orb-backup
bash fixtures/darwin-launch-services/rebuild.sh "$b/apple-cli/apple-sdks/MacOSX10.12.sdk" "$b/ls-run/fixture"
llvm-objdump-19 --macho --lazy-bind "$b/ls-run/fixture/kinds.macho"
```
