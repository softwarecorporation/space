# Darwin add-image registration

The SDK's `<mach-o/dyld.h>` specifies that `_dyld_register_func_for_add_image` calls the new callback for every **existing** image during registration. Both x86_64 clients register two distinct functions. Each must have received its own notifications by the time its registration returns. The first must not be notified again of a known image when the second registers. No order between images is required. This does not test later dynamic loads or image removal.

`add-image.macho` expects `_mh_execute_header`. `AddImageProbe` also expects the actual `_mh_dylib_header` returned by `framework_pc` in the existing [UnwindSite framework](../darwin-unwind-sections/). Each known header must occur exactly once per callback, with `slide == (uintptr_t)header - __TEXT.vmaddr` from that header's segment commands. No preferred base or runtime address is hardcoded.

## Stage without an SDK

The checked-in `AddImageProbe.app` contains **only** the linked executable and `Info.plist`. Use a fresh staging directory and copy the existing framework file before running or packaging the bundle. From the repository root:

```sh
fixture=fixtures/darwin-add-image
stage=.amp/in/orb-backup/add-image-stage
framework=UnwindSite.framework/Versions/A/UnwindSite
mkdir -p "$stage"
cp -R "$fixture/AddImageProbe.app" "$stage/"
dest=$stage/AddImageProbe.app/Contents/Frameworks/$framework
mkdir -p "$(dirname "$dest")"
cp "fixtures/darwin-unwind-sections/UnwindProbe.app/Contents/Frameworks/$framework" "$dest"
```

For Space, package `20:$fixture/add-image.macho` or `20:$stage/AddImageProbe.app` with the libSystem provider. Run `darwinrun probe exact` in each image. `exact` rejects callbacks for *any* additional header: only one image per callback standalone, two linked. On success the client prints exactly the corresponding LF-terminated `expected-standalone.txt` or `expected-linked.txt` and exits 0.

On macOS, omit `exact`: dyld also reports system dylibs. To compare stdout and exit status on an Intel Mac or Apple silicon with Rosetta, after staging:

```sh
arch -x86_64 "$fixture/add-image.macho" > "$stage/standalone.txt" && diff -u "$fixture/expected-standalone.txt" "$stage/standalone.txt"
arch -x86_64 "$stage/AddImageProbe.app/Contents/MacOS/AddImageProbe" > "$stage/linked.txt" && diff -u "$fixture/expected-linked.txt" "$stage/linked.txt"
```

Status 1 is invalid arguments; 2 is an invalid reference header from the framework; 3 and 4 mean the first or second callback, respectively, failed its immediate check; 5 means the first callback no longer meets the contract after the second registration. These failures print nothing. Status 6 is an output error.

## Rebuild in the orb

Use Debian Clang/LLD 19.1.7 and the [pinned macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check):

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-add-image/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/add-image-rebuilt"
```

The script stages the existing framework, links both variants from `main.c` against the SDK, checks imports and dependencies (including the dyld symbol's libSystem binding), and byte-compares both executables with the fixtures. It does not need a native Mac to check reproducibility.
