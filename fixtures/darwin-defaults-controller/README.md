# Shared defaults controller

`defaults-controller.m` uses the macOS 10.12 SDK declarations. In Space,
`darwinrun controller check` expects two keys to start absent, writes opposite
Boolean values through the controller's `values` object, then swaps them through
`standardUserDefaults`. Each write must be visible from the other interface
without a save. Both keys remain set on exit so another launch can test reset.

`darwinrun controller kvo` registers a `Watcher` twice for `values.SpaceKVOProbe`
with different context addresses and options zero. Its callback checks `_cmd`,
the observed controller, the path, the context, the `NSKeyValueChangeKindKey`
entry, the absence of old/new entries and the committed value. Writes through
the values accessor, standard defaults and current-domain CFPreferences notify;
another key and another application domain do not. Removing one context leaves
the other active. After removing that registration no further callbacks run.

The `observe` control still exits 127: the defaults object has no supported
callback. `nested`, `options` and `wrong-context` must also exit 127, not
silently register or remove anything. These are Space limits. On an x86_64
Mac, `./defaults-controller.macho native-kvo` exercises the two Objective-C
write paths and both removal forms without assuming that direct CFPreferences
writes deliver native KVO. The unchanged x86_64 client passed this mode under
Rosetta on macOS 27.2 with a disposable executable name and preferences domain.

From the repository root, reproduce the executable with Clang/LLD 19.1.7
and the [pinned SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/defaults-controller/rebuild
bash fixtures/darwin-defaults-controller/rebuild.sh "$sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/defaults-controller.macho"
```

The rebuild compares bytes with the included 19,424-byte x86_64 PIE (SHA-256
`5c882f1901abac389840001d2c2f77cdf3cca65de67127c54e9fc4e0526f456f`).
The linker, not the source header, determines the provider:

| Mach-O ordinal | Library | Bindings |
| --- | --- | --- |
| 1 | AppKit | `NSUserDefaultsController` class |
| 2 | CoreFoundation | `NSUserDefaults`, `NSObject` class/metaclass, CFBoolean constants, preference scopes, `CFPreferencesSetValue`, constant string class reference |
| 3 | Foundation | `NSKeyValueChangeKindKey` |
| 4 | libobjc | `objc_msgSend`, empty cache |
| 5 | libSystem | `exit`, `puts`, `strcmp`, `dyld_stub_binder` |
