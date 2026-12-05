# Foundation `NSByteCountFormatter`

This x86_64 macOS 10.12 SDK client uses the default file count style. It changes only `zeroPadsFractionDigits` and prints Foundation's strings without normalizing their spelling, spacing, or punctuation.

## Compare the formatted strings

`en_US.txt` is stdout from `arch -x86_64 ./byte-count.macho check` on macOS 27.2 with `AppleLocale=en_US`. The Space foreign-syscall gate compares the same binary's output byte-for-byte with that transcript. This covers the default file count style, not general locale support.

The client uses `alloc` and `init` to create two distinct instances. It checks that runtime lookup reports `NSFormatter` as the direct superclass of `NSByteCountFormatter`. Both instances must start with `zeroPadsFractionDigits == NO`. The client sets the first to `YES`, verifies the second remains `NO`, then sets the second to `YES` and the first back to `NO`.

For each signed byte count the client prints two lines: first without zero padding, then with padding. The inputs include both sides of unit-promotion boundaries and both `long long` limits. It saves all 56 `NSString *` results before sending `UTF8String` or calling `puts`, so one shared mutable buffer would fail the comparison. This tests contents across calls, not retain counts or lifetime across an autorelease pool drain.

## Check rejection separately

Run `byte-count.macho unsupported` in a fresh invocation. It sends the public `-allowedUnits` getter to an initialized formatter. Apple Foundation implements the getter, so the expected macOS outcome is `NSByteCountFormatter allowedUnits returned` and exit 90. In Space, require rejection at the unsupported selector, without the return marker. A load or initialization failure does not count as selector rejection.

## Rebuild and inspect

Use Clang and LLD 19.1.7 and the [macOS 10.12 SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect) at `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```sh
work=.amp/in/orb-backup/apple-cli
out=$work/byte-count-rebuild
bash fixtures/darwin-byte-count/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/byte-count.macho"
sha256sum "$out/byte-count.macho"
```

The script checks the rebuild byte-for-byte against `byte-count.macho` (13,272 bytes; SHA-256 `9453f41f7924a4734f82c8395488a522bf6f7bc466d2741f8e0c985d3bbd5c97`). The class reference binds to Foundation (ordinal 2). libobjc supplies `objc_msgSend`, `objc_getClass`, and `class_getSuperclass`. libSystem supplies `puts`, `strcmp`, and `dyld_stub_binder`.
