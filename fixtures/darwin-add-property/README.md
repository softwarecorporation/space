# SDK `class_addProperty` probe

Run the same `add-property.macho` on macOS and Space for the default case. On macOS, run `./add-property.macho` from this directory (Intel or Rosetta). On Space, select this fixture in the boot image and issue all three commands below, in order, in one boot. Each command starts a new guest activation.

| Platform and command | argc | argv strings | Expected guest stdout | Exit |
| --- | ---: | --- | --- | ---: |
| macOS: `./add-property.macho` | 1 | `["./add-property.macho"]` | `class_addProperty registration: PASS` | 0 |
| Space: `darwinrun add-property` | 1 | `["add-property"]` | `class_addProperty registration: PASS` | 0 |
| Space: `darwinrun add-property bounded` | 2 | `["add-property", "bounded"]` | `class_addProperty capacity: PASS` | 0 |
| Space: `darwinrun add-property` | 1 | `["add-property"]` | `class_addProperty registration: PASS` | 0 |

Each stdout line ends in LF; expected guest stderr is empty. Each argv vector is null-terminated. The last Space launch checks that registrations do not survive a guest activation.

The default case adds `gauge` with the ordered attributes `N,Ti,V_gauge`. It changes the stack-backed name, type and ivar strings immediately after registration, then checks the original name and exact encoding using `class_getProperty`, `property_getName` and `property_getAttributes`. No getter or setter should appear. The leaf inherits `gauge` and the compiler-emitted `fixedGauge`; attempts to add either on the base or the leaf must return `NO` without modifying either record. An unrelated peer can add its own `gauge` with `(NULL, 0)` attributes: lookup must return the same name but an empty, non-null attribute string.

`bounded` is a **Space-only** expectation, not a macOS limit. It fills one class with distinct names (`slot00` through `slot99`) until registration returns `NO`. At least one must succeed and one must fail. The refused name must be absent, and every prior name, its `Ti` encoding, and the original static property must remain intact. The test does not prescribe the exact capacity.

The [concurrent metadata check](../darwin-add-protocol/README.md#concurrent-property-and-protocol-registration) exercises this API with two adders, a concurrent reader, and names and attributes on the guest worker stack.

## Rebuild

Use [the pinned macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check) and Debian Clang/LLD 19.1.7. From the repository root:

```bash
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/add-property-fixture
for run in one two; do bash fixtures/darwin-add-property/rebuild.sh "$sdk" "$out/$run" || exit 1; done
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/two/add-property.macho"
```

Both builds must match the fixture byte for byte: 18,448 bytes; SHA-256 `6a717fdbdd771fa6633271606ee5535f5f34f53f33d1bed7c385404fc24ec32d`. The only libobjc imports beyond the four property APIs are `_objc_getClass`, `_objc_msgSend`, `__objc_empty_cache`, `_OBJC_CLASS_$_NSObject`, and `_OBJC_METACLASS_$_NSObject`. The libSystem imports are `_puts`, `_strcmp`, and `dyld_stub_binder`. There is no Foundation dependency.
