# Darwin Objective-C catch and finally

Run `catch.macho` without arguments on native macOS and as a Space Darwin guest.
Success is **exit 0 and exactly `1F2IBSZ` followed by LF on stdout**. To compare on a Mac:

```sh
cd fixtures/darwin-objc-catch
arch -x86_64 ./catch.macho >native.txt && cmp expected.txt native.txt
```

The client constructs two non-nil, distinct objects before either throw. Both have the
same exception name; the checks compare object pointers, not names. The second throw
runs inside the first object's `@finally`, while the first exception is still caught.

| Trace | Required behavior |
| --- | --- |
| `1F` | Throw the `LeafException`. At entry to its `@finally` the first object's extra retain balance must be positive. |
| `2I` | Throw the separate `ProbeException`. Skip `GroupException *`; `@catch (id)` must receive the second pointer. Both objects must have positive balances in this catch. |
| `B` | Immediately after the nested catch, only the first object still has an outstanding balance. |
| `S` | Rethrow the first exception. Skip `WrongException` (a sibling of `LeafException`); the superclass catch must receive the original first pointer, still retained. |
| `Z` | After returning from the superclass catch, both balances must be zero. |

**What lifetime is measured:** `ProbeException` overrides MRC `-retain` and `-release`,
records the change for that exact object, and forwards to `super`. The baseline is taken
after both initializers, before either throw. The client keeps its own allocation references
until after `Z` and sends no retain/release messages during the observation window. The
first object's extra balance must never fall to zero from `F` through `S`, even briefly
between catches. The test does not require an exact number of retains, inspect `retainCount`,
or claim to test deallocation. Wrong catch selection records `W`; a failed identity,
balance check or trace overflow records `!`. The client supplies no exception runtime.

**Rethrow is required on the success path.** Clang lowers the inner `@finally` to
an implicit catch: `_objc_begin_catch`, execute the finally body (including the nested
throw and catch), then `_objc_exception_rethrow` (no argument). While unwinding the
rethrow, another pad ends that catch and calls
`__Unwind_Resume`. The same object must arrive at the outer typed handler. The second
source `@throw object` is a fresh throw, not a rethrow. `_objc_terminate` is also
imported by generated exceptional control flow; it must not run on success.

## Reproduce and inspect

From the repository root with Debian Clang/LLD 19.1.7 and the [pinned macOS 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-objc-catch/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/objc-catch-rebuilt"
exe=$work/objc-catch-rebuilt/catch.macho
llvm-nm-19 -um "$exe"
llvm-objdump-19 --macho --dylibs-used --unwind-info --bind --lazy-bind -d "$exe"
```

The rebuild compares the x86_64 PIE byte-for-byte with `catch.macho`. Its compact
unwind table has two LSDA descriptors and one imported personality. These are the
complete undefined symbols, using Mach-O spellings:

| Dylib | Imports |
| --- | --- |
| libobjc | `_OBJC_EHTYPE_id`, `_OBJC_METACLASS_$_NSObject`, `___objc_personality_v0`, `__objc_empty_cache`, `_objc_begin_catch`, `_objc_ehtype_vtable`, `_objc_end_catch`, `_objc_exception_rethrow`, `_objc_exception_throw`, `_objc_msgSend`, `_objc_msgSendSuper2`, `_objc_terminate`, `_object_getClass` |
| CoreFoundation | `_OBJC_CLASS_$_NSException`, `_OBJC_METACLASS_$_NSException`, `___CFConstantStringClassReference` |
| libSystem | `__Unwind_Resume`, `_puts`, `dyld_stub_binder` |
| Foundation | Linked for the public `NSException` API; the 10.12 SDK binds its class and metaclass to CoreFoundation. No direct symbol binds to Foundation. |

The typed `GroupException` and `WrongException` EH records live in the executable;
both bind their vptr to `_objc_ehtype_vtable` with a 16-byte addend. Only the `id`
EH record is imported.
