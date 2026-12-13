# Shared defaults controller

`defaults-controller.m` uses the macOS 10.12 SDK declarations. In Space,
`darwinrun controller check` expects two keys to start absent, writes opposite
Boolean values through the controller's `values` object, then swaps them through
`standardUserDefaults`. Each write must be visible from the other interface
without a save. Both keys remain set on exit so another launch can test reset.

`darwinrun controller kvo` registers a `Watcher` twice for `values.SpaceKVOProbe`
with different context addresses. Only the second requests `NSKeyValueObservingOptionNew`.
Its callback checks `_cmd`,
the observed controller, the path, the context, the `NSKeyValueChangeKindKey`
entry, the absence of `old` and the committed value. Only the second receives
`new`, including `kCFNull` on removal. Writes through
the values accessor, standard defaults and current-domain CFPreferences notify;
another key and another application domain do not. Removing one context leaves
the other active. After removing that registration no further callbacks run.

The `observe` control still exits 127: the defaults object has no supported
callback. `nested`, `options` (old value) and `wrong-context` must also exit 127, not
silently register or remove anything. These are Space limits. On an x86_64
Mac, `./defaults-controller.macho native-kvo` exercises the two Objective-C
write paths and both removal forms without assuming that direct CFPreferences
writes deliver native KVO. Only the earlier options-zero client was tested
under Rosetta on macOS 27.2.

From the repository root, reproduce the executable with Clang/LLD 19.1.7
and the [pinned SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/defaults-controller/rebuild
bash fixtures/darwin-defaults-controller/rebuild.sh "$sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/defaults-controller.macho"
```

The rebuild compares bytes with the included 19,464-byte x86_64 PIE (SHA-256
`7a59ab1611fb7fac87eae77f3c73a1df96320a7df7a676b7974013305484aef1`).
The linker, not the source header, determines the provider:

| Mach-O ordinal | Library | Bindings |
| --- | --- | --- |
| 1 | AppKit | `NSUserDefaultsController` class |
| 2 | CoreFoundation | `NSUserDefaults`, `NSObject` class/metaclass, CFBoolean constants, `kCFNull`, preference scopes, `CFPreferencesSetValue`, constant string class reference |
| 3 | Foundation | `NSKeyValueChangeKindKey` |
| 4 | libobjc | `objc_msgSend`, empty cache |
| 5 | libSystem | `exit`, `puts`, `strcmp`, `dyld_stub_binder` |
