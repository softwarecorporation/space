# NSBundle for a static class

`client.macho` is a macOS 10.12 SDK executable that defines `AppMarker` and
`AppChild`. It loads the existing [Markers.framework](../darwin-image-classes/)
at `@rpath/Markers.framework/Versions/A/Markers`. No SDK files are packaged.

The `class-bundle` cases in `scripts/check-foreign-syscalls.sh` run the same
executable and framework under two `.app` names. The client takes the expected
absolute framework executable path as its only argument. Both app classes must
resolve to `mainBundle`; the two framework classes must resolve to one other
bundle, even across interleaved lookups. Only the main bundle may find the
packaged `OnlyMain.txt`. Passing an incorrect expected path must yield exit 7;
the next launch with the real path must print `class bundle: PASS` and exit 0.
These cases do not cover provider classes or runtime-created classes.

`directory PATH EXPECTED_ID` copies the Info.plist dictionary from a guest
directory URL, drains the pool, checks the identifier and releases the copy.
`nil` expects no dictionary. The gate alternates app and framework directories
and checks omitted, unselected and malformed manifests.

The `ids EXPECTED_MAIN EXPECTED_FRAMEWORK` mode reads both `bundleIdentifier`
values (`nil` means no identifier). The gate renames the containing bundle,
uses identifiers unrelated to either executable name, and stages manifests
using `stage-identifiers.py`. It tests independent main-only and framework-only
selection, absent keys, a Boolean main identifier, duplicate framework keys,
and a truncated closing tag after a valid framework identifier. The normal
bundle resource call still cannot see the framework's metadata or vice versa.

On macOS 27.2 the same x86_64 client returned `org.example.host` and
`net.other.plugin` under Rosetta with the standard `Versions/Current`,
`Markers` and `Resources` symlinks in the staged framework. Space reads the
explicitly selected physical version and does not need those links.

The `info CASE` mode queries both selected manifests using a dynamically
constructed key. It checks that the two bundles return different values,
including strings, Booleans and ordered string arrays. Its controls cover
missing keys, duplicate keys, truncated input, a non-string key, an embedded
NUL and values outside the reader's bounds. A retained string and array must
survive their producing autorelease pool. Repeated lookups run past the CF
slot count to check that the pool releases temporary owners.

`copy good` assigns the selected app and framework identifiers to an atomic
copy property, replaces and clears it, drains the pool and releases the
caller's claim. Both bundle caches remain readable. The client requests the
10.7 Objective-C runtime ABI so Clang emits the same `objc_setProperty` and
`objc_getProperty` calls as SUHost. `copy unrelated` tries an ordinary
Foundation string with identical bytes; Space must still exit 127.

`copy good` also sends `isEqualToString:` to the identifier, a separate
Foundation string, CF strings and an appended string. It requires agreement
in both directions between a UTF-16 literal and the appended string. A
different low surrogate, a changed character after NUL, and a shorter string
must each compare unequal.

To rebuild and compare the executable, run `bash fixtures/darwin-class-bundle/rebuild.sh
/path/to/MacOSX10.12.sdk output-directory` with Clang and LLD 19.
