# Shortcut recorder and Sloth text attributes

Run the same x86_64 MacOSX10.12 SDK client on macOS or via `darwinrun`.
On an Intel Mac, or an Apple silicon Mac with Rosetta installed:

```sh
for mode in paragraph shadow ownership recorder; do
  arch -x86_64 ./client.macho "$mode" || exit $?
done
```

`paragraph` checks a shared default, independent mutable copies, and a snapshot
that outlives its source. `shadow` uses the recorder's offset and a second,
asymmetric size, then drains the color factory's pool. `ownership` supplies an
NSColor subclass whose copy is distinct and counts deallocations on replacement
and final release. `recorder` inserts both values under the SDK's attribute
keys, releases the original owners and reads them back from the dictionary.
Each positive mode prints its own PASS line and exits zero.

On Space, `attributed` checks the fixed light control color and a red foreground
that survives mutation of the original dictionary and pool drainage. A second
string with nil attributes spans three UTF-16 units (`a` and an apple emoji).
`bad-index` requests the first unit past the end and must exit 127. The gate
then reruns `attributed` in a fresh activation.

Space-only `set` attempts to apply the shadow and must exit 127. The provider
does not draw shadows or lay out text. The macOS client is a comparison to run,
not a claim that these checks have already run on a Mac.

`bash rebuild.sh /path/to/MacOSX10.12.sdk out` checks a byte-for-byte rebuild.
