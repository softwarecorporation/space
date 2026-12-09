# Class names from a loaded Darwin image

`ImageClasses.app` is an x86-64 macOS 10.12 SDK client of `objc_copyClassNamesForImage`.
The executable and its bundled `Markers.framework` each define two different classes.
The client also registers a dynamic class and verifies that the provider's `NSObject`
is visible. Neither may appear in either image's answer.

The probe takes the loaded framework's absolute path as its only argument and
uses `_NSGetExecutablePath` for the executable. It checks both name sets,
their counts and NUL terminators, a NULL count pointer, and independent copies
that can be modified and freed. Wrong paths (including one byte different in
the correct directory), basenames, the install name, and NULL must produce no
array and set the count to zero. Success prints `image classes: PASS` and exits 0.

Rebuild and byte-compare both Mach-O files with Clang/LLD 19 and the
[pinned SDK](../darwin-cli/README.md#rebuild-and-check):

```sh
w=.amp/in/orb-backup/image-classes
bash fixtures/darwin-image-classes/rebuild.sh \
  .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk "$w/recheck"
```

Package `20:fixtures/darwin-image-classes/ImageClasses.app` with just
`21:libsystem.bin` and `24:libobjc.bin`. Run the following command twice in
one QEMU boot. If the bundle is renamed before packaging, change the `.app`
component in the argument accordingly; the executable name does not change.

```text
darwinrun probe /Applications/ImageClasses.app/Contents/Frameworks/Markers.framework/Versions/A/Markers
```

The guest resolves exactly the absolute launch path or the framework's checked
`LC_ID_DYLIB` expanded at the selected `@executable_path/../Frameworks`
runpath. Names are borrowed from the selected image's static ObjC2 metadata;
only the returned pointer array belongs to the caller. This does not load
other images or implement Swift metadata, aliases, or new kernel facilities.
