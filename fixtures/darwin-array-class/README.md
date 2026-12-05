# CoreFoundation-ordinal NSArray

[array-class.m](array-class.m) uses Foundation's public `NSArray` header but
does not link Foundation. The macOS 10.12 SDK exports the Objective-C class
and metaclass through CoreFoundation. Clang emits references to both for the
empty `ArrayBindProbe` subclass; the test inspects its superclass pointers
without instantiating it. A separate class reference is used by `[NSArray alloc]`.

| Exit | Failed check |
| ---: | --- |
| 1 | The bound superclass of `ArrayBindProbe` matches the non-null result of `objc_getClass("NSArray")`. |
| 2 | `objc_getMetaClass("NSArray")` is non-null, distinct from the class, and equals both the class's `isa` and the superclass of the probe's metaclass. |
| 3 | `[[NSArray alloc] init]` returns a non-nil object whose `count` is zero. No concrete array subclass identity is assumed. |
| 4 | `puts` writes `CoreFoundation NSArray: PASS` followed by a newline. |

## Rebuild and inspect

Use Clang/LLD 19.1.7 and the [macOS 10.12 SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-array-class/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/array-class-rebuild"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/array-class-rebuild/array-class.macho"
```

The script compares the rebuilt x86_64 PIE byte-for-byte with `array-class.macho`
(13,616 bytes; SHA-256 `11bac9cb774dba83107880e697c00e4a75b39eafbc7b1f3ee4207f6f2b384658`).
The three load commands, in ordinal order, name libobjc (1), CoreFoundation
(2), and libSystem (3). Ordinal 2 supplies `_OBJC_CLASS_$_NSArray` in both
`__objc_data` and `__objc_classrefs`, and `_OBJC_METACLASS_$_NSArray` in
`__objc_data`. The root NSObject metaclass binds to libobjc. Nothing in the
binary is patched after linking.
