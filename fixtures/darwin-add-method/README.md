# SDK method mutation and strong-store probes

Select `add-method.macho` in the Space boot image. Issue these commands **in order, in one boot**. Each starts a separate guest activation. The columns give guest stdout (each printed line ends in `\n`) and exit status, not supervisor diagnostics. Each argv vector has a trailing null pointer.

| Space command | argc | argv strings | Guest stdout | Exit |
| --- | ---: | --- | --- | ---: |
| `darwinrun add-method` | 1 | `['add-method']` | `class_addMethod dispatch: PASS` | 0 |
| `darwinrun add-method bounded` | 2 | `['add-method', 'bounded']` | `class_addMethod capacity: PASS` | 0 |
| `darwinrun add-method noncode` | 2 | `['add-method', 'noncode']` | empty | 127 |
| `darwinrun add-method replace` | 2 | `['add-method', 'replace']` | `method replacement: PASS` | 0 |
| `darwinrun add-method replace-noncode` | 2 | `['add-method', 'replace-noncode']` | empty | 127 |
| `darwinrun add-method set-noncode` | 2 | `['add-method', 'set-noncode']` | empty | 127 |
| `darwinrun add-method strong` | 2 | `['add-method', 'strong']` | `objc_storeStrong ordering: PASS` | 0 |
| `darwinrun add-method` | 1 | `['add-method']` | `class_addMethod dispatch: PASS` | 0 |

On macOS (Intel or Rosetta), run `./add-method.macho && ./add-method.macho replace && ./add-method.macho strong` from this directory. The three pass lines and exit statuses should match the table; expected guest stderr is empty. Do not use `bounded` or the three `noncode` cases as macOS oracles.

The default path makes three successful registrations. `AddLeaf` overrides an inherited instance method without changing `AddBase`'s implementation. The same `mix:with:` selector gets different IMPs on `AddLeaf` and its metaclass. An own static method and both own dynamic methods refuse replacement. Ordinary message sends check the receiver, `_cmd`, argument order and return values. `+instancesRespondToSelector:` must distinguish class from instance methods and must not expose a leaf method on its parent. Repeating the default launch checks that registration starts from unmodified classes again.

`replace` calls `class_replaceMethod` on the base's own `-score:with:`. The old IMP still returns 25, but ordinary dispatch now returns 52 on both base and leaf. The base `Method` handle and compiler encoding `i24@0:8i16i20` stay unchanged, despite the supplied `i@:ii`. Replacing the inherited selector on the leaf instead returns NULL and creates a distinct handle with exactly the supplied encoding. `method_setImplementation` then changes that leaf method and the base's `+score:with:` independently. Both handles and type strings remain stable. The guest calls the returned prior IMPs with the original `int (id, SEL, int, int)` ABI, then checks the new implementations by normal message sends. Failures exit 12–17. See objc4's [own-method lookup and replace-or-add paths](https://github.com/apple-oss-distributions/objc4/blob/fb265098298302243cd7eeaa1f63f0ba7786dd9a/runtime/objc-runtime-new.mm#L8322-L8343) and [implementation swap](https://github.com/apple-oss-distributions/objc4/blob/fb265098298302243cd7eeaa1f63f0ba7786dd9a/runtime/objc-runtime-new.mm#L4732-L4765).

`strong` calls libobjc's `objc_storeStrong` five times in MRC code. The SDK's libobjc stub exports it; the [Darwin ABI declaration](https://github.com/apple-oss-distributions/objc4/blob/fb265098298302243cd7eeaa1f63f0ba7786dd9a/runtime/objc-internal.h#L1155-L1159) is `void objc_storeStrong(id *location, id obj)`. Two objects override `retain` and `release`, record the receiver, and forward to `super`. Installing A retains A; replacing it with B retains B, then releases A, **which must already see B in the slot**. B-to-B produces no callback. Clearing releases B, which sees nil; clearing again produces no callback. This checks the [objc4 ordering and identity fast path](https://github.com/apple-oss-distributions/objc4/blob/fb265098298302243cd7eeaa1f63f0ba7786dd9a/runtime/NSObject.mm#L269-L285) without constraining the slot's contents during retain. Failures exit 18–23.

The fixture then releases its original `+new` ownership of A and B. Each final release must call that object's `-dealloc` exactly once, in order; each override forwards to `[super dealloc]`. A missing or early disposal fails the trace (27–28 for the final two releases).

## Space-only cases

`bounded` registers six distinct selectors, then checks that adding a seventh returns `NO`, does not make that selector discoverable and leaves the first IMP callable.

`noncode` passes the immutable `nullaryTypes` string in `__TEXT,__const` as both the type encoding and the IMP. The selector and encoding are valid, but the IMP is outside `__TEXT,__text`, even though it is in the same executable segment. This is a **registration-time** rejection: the guest must terminate with status 127 inside `class_addMethod`. The probe does not attempt to dispatch the selector or invoke the pointer; any return from registration instead exits 10.

`replace-noncode` passes the data address of `binaryTypes` to `class_replaceMethod` on the base's own static method. `set-noncode` first obtains the inherited method handle and passes the same data address to `method_setImplementation`. Each mutation must independently terminate the activation with status 127 before it returns; neither probe calls the invalid target. A returned mutation instead exits 24 or 26; lookup failure in `set-noncode` exits 25.

## Reproduce

Use the [pinned macOS 10.12 SDK checkout](../darwin-cli/README.md#rebuild-and-check) at `041600eda65c6a668f66cb7d56b7d1da3e8bcc93` and Debian Clang/LLD 19.1.7. From the repository root:

```bash
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/add-method-fixture/extended
for run in one two; do bash fixtures/darwin-add-method/rebuild.sh "$sdk" "$out/$run" || exit 1; done
sha256sum fixtures/darwin-add-method/add-method.macho "$out"/{one,two}/add-method.macho
llvm-objdump-19 --macho --bind --lazy-bind "$out/two/add-method.macho"
```

Both builds matched the 19,912-byte fixture byte for byte (SHA-256 `9935a566b0c171f377fb88952b411c73b9d7162a13d723c075e11a72ed6bbff3`). The only dylibs are libobjc and libSystem. In addition to `_class_addMethod`, the fixture imports `_class_replaceMethod`, `_method_setImplementation`, `_class_getInstanceMethod`, `_method_getTypeEncoding` and `_objc_storeStrong`. `_objc_msgSendSuper2` forwards the MRC callbacks. No tested runtime function is implemented by the guest. These build and binding checks do not run the fixture on either platform.

## Concurrent method writers

On Linux x86-64, run [check-worker.c](check-worker.c) against emitted provider bytes:

```bash
out=.amp/in/orb-backup/method-worker/check
mkdir -p "$out"
source scripts/darwin-providers.sh
build_darwin_providers "$out"
clang -O2 -Wall -Wextra -Werror -fPIE -pie -pthread fixtures/darwin-add-method/check-worker.c -o "$out/check-worker"
"$out/check-worker" "$out/libobjc.bin" "$out/libsystem.bin"
"$out/check-worker" "$out/libobjc.bin" "$out/libsystem.bin" legacy
```

Two pthreads share one guest method table. Over 2,000 rounds, exactly one duplicate add must succeed. Concurrent replacements of an absent method, a dynamic method and an existing static method must return the previous IMPs in an order consistent with the final dispatch. A reader races publication of both a new method and a static overlay. The host clears the six rows only between rounds, when neither participant is accessing them. A 30-second timeout bounds each run.

The writers share byte `0x101` of the private GCD2 queue page (`0x61010101`). On x86-64 each row's aligned key publishes the initialized payload; readers do not take the lock, and no IMP runs under it. The `legacy` control masks the GCD2 marker and leaves the queue page unmapped. This probe executes guest exports directly; it does not test worker admission or scheduling in Space.
