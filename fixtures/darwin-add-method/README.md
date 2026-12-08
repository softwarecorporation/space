# SDK `class_addMethod` probe

Select `add-method.macho` in the Space boot image. Issue these commands **in order, in one boot**. Each starts a separate guest activation. The columns give guest stdout (each printed line ends in `\n`) and exit status, not supervisor diagnostics. Each argv vector has a trailing null pointer.

| Space command | argc | argv strings | Guest stdout | Exit |
| --- | ---: | --- | --- | ---: |
| `darwinrun add-method` | 1 | `['add-method']` | `class_addMethod dispatch: PASS` | 0 |
| `darwinrun add-method bounded` | 2 | `['add-method', 'bounded']` | `class_addMethod capacity: PASS` | 0 |
| `darwinrun add-method noncode` | 2 | `['add-method', 'noncode']` | empty | 127 |
| `darwinrun add-method` | 1 | `['add-method']` | `class_addMethod dispatch: PASS` | 0 |

The default path makes three successful registrations. `AddLeaf` overrides an inherited instance method without changing `AddBase`'s implementation. The same `mix:with:` selector gets different IMPs on `AddLeaf` and its metaclass. An own static method and both own dynamic methods refuse replacement. Ordinary message sends check the receiver, `_cmd`, argument order and return values. `+instancesRespondToSelector:` must distinguish class from instance methods and must not expose a leaf method on its parent. Repeating the default launch checks that registration starts from unmodified classes again.

The other two paths are **Space-specific**, not expectations for macOS. `bounded` registers six distinct selectors, then checks that adding a seventh returns `NO`, does not make that selector discoverable and leaves the first IMP callable.

`noncode` passes the immutable `nullaryTypes` string in `__TEXT,__const` as both the type encoding and the IMP. The selector and encoding are valid, but the IMP is outside `__TEXT,__text`, even though it is in the same executable segment. This is a **registration-time** rejection: the guest must terminate with status 127 inside `class_addMethod`. The probe does not attempt to dispatch the selector or invoke the pointer; any return from registration instead exits 10.

## Reproduce

Use the [pinned macOS 10.12 SDK checkout](../darwin-cli/README.md#rebuild-and-check) at `041600eda65c6a668f66cb7d56b7d1da3e8bcc93` and Debian Clang/LLD 19.1.7. From the repository root:

```bash
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/add-method-fixture
for run in one two; do bash fixtures/darwin-add-method/rebuild.sh "$sdk" "$out/$run" || exit 1; done
llvm-objdump-19 --macho --bind --lazy-bind "$out/two/add-method.macho"
```

Both rebuilds must match the fixture byte for byte (SHA-256 `7c1d9b74ed16a883d744c6473c857a4ab41b47a587f6c04a42d693d8918149f9`). Selector names and type encodings are immutable image strings. No Foundation or private runtime is linked. The libobjc imports are `_class_addMethod`, `_objc_getClass`, `_object_getClass`, `_objc_msgSend`, `__objc_empty_cache`, `_OBJC_CLASS_$_NSObject` and `_OBJC_METACLASS_$_NSObject`; libSystem supplies `_strcmp`, `_puts` and `dyld_stub_binder`.
