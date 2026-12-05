# AppKit regular font weight

The [client](font-weight.m) uses the macOS 10.12 SDK's `NSFontDescriptor.h`,
which declares `NSFontWeightRegular` available from 10.11. Targeting 10.10
makes the symbol import weak. The client also reads the public `NSApp` variable
declared in `NSApplication.h`; this strong import keeps AppKit a required library.
The client returns 4 if `NSApp` does not start nil, 1 if the font-weight address
is null, 2 if the eight bytes there are not binary64 positive zero (including
negative zero), and 3 if `puts` fails.
Success prints `AppKit regular weight: PASS` followed by LF and returns 0.
This checks an exported scalar, not font selection or rendering.

From the repository root, with Clang and LLD 19.1.7 and the [10.12 SDK
checkout](../darwin-appkit/README.md#rebuild-and-inspect):

```bash
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/weak-weight-fixture
bash fixtures/darwin-font-weight/rebuild.sh "$sdk" "$out"
llvm-nm-19 -m "$out/font-weight.macho"
llvm-objdump-19 --macho --private-headers --bind --lazy-bind --weak-bind "$out/font-weight.macho"
```

The rebuild compares the result byte-for-byte with [font-weight.macho](font-weight.macho).
`_NSFontWeightRegular` is an undefined nlist entry with `N_WEAK_REF` and a
regular `__DATA,__got` pointer bind with `weak_import` and zero addend. Its
provider is ordinal 1, `/System/Library/Frameworks/AppKit.framework/Versions/C/AppKit`
(`LC_LOAD_DYLIB`), which also supplies `_NSApp` via an ordinary GOT bind.
Ordinal 2, `/usr/lib/libSystem.B.dylib` (`LC_LOAD_DYLIB`), provides
`dyld_stub_binder` (regular) and `_puts` (lazy). There are no other imports,
no `LC_LOAD_WEAK_DYLIB`, and no entries in the separate weak-bind table.
