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
These cases do not cover provider classes, runtime-created classes, or resources
inside frameworks.

To rebuild and compare the executable, run `bash fixtures/darwin-class-bundle/rebuild.sh
/path/to/MacOSX10.12.sdk output-directory` with Clang and LLD 19.
