# Shared defaults controller

`defaults-controller.m` uses the macOS 10.12 SDK declarations. In Space,
`darwinrun controller check` expects two keys to start absent, writes opposite
Boolean values through the controller's `values` object, then swaps them through
`standardUserDefaults`. Each write must be visible from the other interface
without a save. Both keys remain set on exit so another launch can test reset.

`darwinrun controller observe` runs the same checks, prints a marker, and
sends `addObserver:forKeyPath:options:context:` to the controller for the key
path `values.enabled`, with the defaults object as the observer.
Space must refuse that message with exit 127. If it returns, the client prints
a second marker. The QEMU check requires the first marker, no second marker,
and a successful `check` after the refusal. Neither the per-launch store nor
the KVO refusal is an assertion about native macOS behavior.

From the repository root, reproduce the executable with Clang/LLD 19.1.7
and the [pinned SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/defaults-controller/rebuild
bash fixtures/darwin-defaults-controller/rebuild.sh "$sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/defaults-controller.macho"
```

The rebuild compares bytes with the included 13,688-byte x86_64 PIE (SHA-256
`ba7b7b35f5c2c3cfa8be24c8e4e85759d28e4a8103b0cd5f9c542269e94a8683`).
The linker, not the source header, determines the provider:

| Mach-O ordinal | Library | Bindings |
| --- | --- | --- |
| 1 | AppKit | `NSUserDefaultsController` class |
| 2 | CoreFoundation | `NSUserDefaults` class, `kCFBooleanFalse`, `kCFBooleanTrue`, constant string class reference |
| 3 | libobjc | `objc_msgSend` |
| 4 | Foundation | load command; no direct binds |
| 5 | libSystem | `puts`, `strcmp`, `dyld_stub_binder` |
