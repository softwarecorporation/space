# Objective-C object ownership in a copied Block

Sparkle's `SUPlainInstaller.m` captures an Objective-C object in a Block
submitted for asynchronous work. This client tests the ownership part of that
operation, not the dispatch queue or the installer. It uses the 10.12 SDK's
`Block_copy` and `Block_release` macros under manual reference counting.

Run `block-object.macho` without arguments on macOS (Intel or Rosetta). On
Space package the same image in record 20 with libSystem (21) and libobjc
(24), then run `darwinrun probe`. Require exit 0, empty stderr, and stdout
byte-for-byte equal to [expected.txt](expected.txt), including its final LF:

```text
direct
RrVrD
nested
RrVrD
```

`CaptureProbe` is an `NSObject` subclass. Its retain, release and dealloc
overrides record the receiver and event, then call `super`; they do not
simulate reference counts. Each case starts with a fresh object from `+new`:

| Operation | Cumulative events required |
| --- | --- |
| Construct stack literals in the helper | none |
| First copy from the stack, then return from the helper | `R` (retain) |
| Drop the caller's original object ownership | `Rr` (release, no dealloc) |
| Overwrite 512 bytes of stack; copy the heap Block again | still `Rr` |
| Release the first Block reference | still `Rr` |
| Invoke the remaining reference | `RrV` (value method on the original object) |
| Release the last Block reference | `RrVrD` (release followed by dealloc) |

The direct Block returns 41. The nested case copies an outer Block that
captures the *inner stack Block*, not the object directly; the outer invokes
the inner and adds one, so it must return 42. Both literals are 40 bytes and
their sole capture is at offset 32. The linked copy and dispose helpers pass
field flag 3 for the object and 7 for the nested Block. Only Clang-generated
helpers call `_Block_object_assign` and `_Block_object_dispose`; application
code uses the public copy/release interface. Neither case requires a queue,
autorelease pool or Foundation framework.

## Rebuild

From the Space root, with Debian Clang/LLD 19.1.7 and the
[pinned 10.12 SDK](../darwin-cli/README.md#rebuild-and-check):

```bash
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
for run in one two; do
  bash fixtures/darwin-block-object/rebuild.sh "$sdk" ".amp/in/orb-backup/block-object-fixture/$run" || exit 1
done
```

Both independent builds matched `block-object.macho`: 14,576 bytes, SHA-256
`e08e4931449f8f0f05f615c97e2ad09909b1647e0398e40c79100985b6e831f1`.
The script checks the exact undefined symbols and dylibs before comparing bytes.

| Library | Mach-O import symbols |
| --- | --- |
| `/usr/lib/libobjc.A.dylib` | `_OBJC_CLASS_$_NSObject`, `_OBJC_METACLASS_$_NSObject`, `__objc_empty_cache`, `_objc_msgSend`, `_objc_msgSendSuper2` |
| `/usr/lib/libSystem.B.dylib` | `__Block_copy`, `__Block_release`, `__Block_object_assign`, `__Block_object_dispose`, `__NSConcreteStackBlock`, `_exit`, `_puts`, `dyld_stub_binder` |
