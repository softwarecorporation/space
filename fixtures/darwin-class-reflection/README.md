# SDK class-reflection probe

`class-reflection.macho` calls the eight libobjc reflection functions imported by Sparkle. It uses Clang-emitted classes, metaclasses, methods, selectors, ivars, and a strong-ivar layout. It does not run Sparkle, instantiate any objects, link Foundation, or read private structures through opaque `Method` or `Ivar` handles.

## Run

On an Intel or Rosetta Mac, run `./class-reflection.macho` from this directory. On Space, once installed as `class-reflection`, run `darwinrun class-reflection`. Each launch expects **exit 0**, empty guest stderr, and exactly `class reflection: PASS` followed by LF on guest stdout. The guest prints nothing before all checks pass. Nonzero exits identify the first failed group:

| Exit | What failed |
| ---: | --- |
| 1 | `class_isMetaClass` distinguishes ordinary classes, the leaf's metaclass, and `Nil`. |
| 2 | `class_getInstanceMethod` returns the same handle for an inherited method and distinct handles for an override. |
| 3 | A class method is found on the metaclass, not the class; missing or null selectors and a nil class yield no method. |
| 4 | `class_respondsToSelector` agrees for direct, inherited, metaclass, missing, and null queries. |
| 5 | `class_getInstanceSize` reports byte sizes 24, 32, and 0 for base, leaf, and `Nil`. |
| 6–7 | `class_getInstanceVariable` preserves inherited handle identity; `ivar_getName` and `ivar_getOffset` match the fields below. |
| 8 | Leaf-only ivars do not appear on the base or metaclass. Missing names and null inputs yield NULL; `ivar_getOffset(NULL)` is zero. |
| 9 | `class_getIvarLayout` returns the base's `11 00` hex bytes, and NULL for the leaf and `Nil`. |

## What pins the results

* **Method is not IMP.** LLD folds the identical `-[ReflectBase reflectOverride]` and `-[ReflectLeaf reflectOverride]` code bodies. Both method records therefore use the *same selector and IMP* (`0x100000800` before slide) but must return *distinct* `Method` handles. Conversely, looking up `reflectInherited` on either class must return the same handle. No method-accessor import is needed to reject a provider that returns an IMP or selector instead of a method. See objc4's [method lookup](https://github.com/apple-oss-distributions/objc4/blob/fb265098298302243cd7eeaa1f63f0ba7786dd9a/runtime/objc-runtime-new.mm#L7350-L7378) and [selector response check](https://github.com/apple-oss-distributions/objc4/blob/fb265098298302243cd7eeaa1f63f0ba7786dd9a/runtime/objc-class.mm#L652-L665).
* **Offsets and sizes are x86_64 Darwin ABI results, not universal constants.** The base starts after `NSObject`'s 8-byte `isa`; `long _stamp` is at 8 and `id _owner` at 16. The leaf adds `unsigned char _flag` at 24. Its raw metadata size is 25, but `class_getInstanceSize` [rounds up to the pointer size](https://github.com/apple-oss-distributions/objc4/blob/fb265098298302243cd7eeaa1f63f0ba7786dd9a/runtime/objc-runtime-new.h#L3133-L3142). Compare Apple's [metaclass/size implementation](https://github.com/apple-oss-distributions/objc4/blob/fb265098298302243cd7eeaa1f63f0ba7786dd9a/runtime/objc-class.mm#L808-L822), [ivar accessors](https://github.com/apple-oss-distributions/objc4/blob/fb265098298302243cd7eeaa1f63f0ba7786dd9a/runtime/objc-runtime-new.mm#L4814-L4831), and [inherited ivar test](https://github.com/apple-oss-distributions/objc4/blob/fb265098298302243cd7eeaa1f63f0ba7786dd9a/test/ivar.m#L41-L67).
* **The strong layout is per declaring class.** From the base's instance start, `0x11` skips the scalar word then scans the strong word; `0x00` terminates. The leaf has no strong ivar of its own and does not inherit the base's bitmap. See objc4's [bitmap decoder](https://github.com/apple-oss-distributions/objc4/blob/fb265098298302243cd7eeaa1f63f0ba7786dd9a/runtime/objc-class.mm#L251-L266) and [class-local base offset](https://github.com/apple-oss-distributions/objc4/blob/fb265098298302243cd7eeaa1f63f0ba7786dd9a/runtime/objc-class.mm#L295-L305).

## Reproduce and inspect

From the repository root, using Debian Clang/LLD 19.1.7 and the [pinned macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check):

```bash
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/class-reflection-fixture
for run in one two; do bash fixtures/darwin-class-reflection/rebuild.sh "$sdk" "$out/$run" || exit 1; done
img="$out/two/class-reflection.macho"
sha256sum fixtures/darwin-class-reflection/class-reflection.macho "$out/one/class-reflection.macho" "$img"
llvm-nm-19 -n "$img" | grep 'reflectOverride]'
llvm-objdump-19 --macho --objc-meta-data --dylibs-used --bind --lazy-bind "$img"
```

Both builds matched the included executable: **15,056 bytes**, SHA-256 `e42964fae0f8ba49f3d5722cfef7ab26811feb0113f12b4b6dc7d8a84b2ba2fc`. `llvm-nm` reports the same text address for both override IMPs. Beyond the eight functions under test, libobjc supplies `objc_getClass`, `object_getClass`, the `NSObject` class/metaclass, the empty cache, and `objc_storeStrong`. The latter appears only in the compiler-emitted `.cxx_destruct` for `_owner`; the image must bind that import even though the probe never creates or destroys an instance. LibSystem supplies `strcmp`, `puts`, and `dyld_stub_binder`. Rebuilding and inspecting the image do not execute it on either platform.
