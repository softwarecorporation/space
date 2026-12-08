# SDK `class_addProtocol` probe

`add-protocol.macho` uses the public Objective-C runtime API. Clang emits all three classes, `ProbeBase`'s static adoption of `ProbeMarker`, and the protocol inheritance edge `ProbeChild <ProbeParent>`. The executable imports only libobjc and libSystem; it does not link Foundation or implement any of the APIs it tests.

## Run twice

On macOS (Intel or Rosetta), from this directory:

```sh
./add-protocol.macho && ./add-protocol.macho
```

On Space, after the fixture has been installed as `add-protocol`, run these in **one boot**:

```text
darwinrun add-protocol
darwinrun add-protocol
```

Expected on each launch: exit `0`, empty guest stderr, and exactly `class_addProtocol registration: PASS` followed by LF on guest stdout. The second activation must see only the original static adoptions. Failure exits identify the first failed stage:

| Exit | Check |
| ---: | --- |
| 1 | Named class and protocol lookup; protocol identities match `@protocol`. |
| 2 | At entry the base lists only its static marker; the leaf and peer list nothing. |
| 3 | Only the base conforms to its marker. It rejects adding that marker again. |
| 4 | Adding to `Nil` fails, conformance with a nil class or protocol is false, and copying from `Nil` yields NULL and count zero. |
| 5 | Adding the child succeeds. A copy taken before the addition with NULL `outCount` remains unchanged; a fresh copy contains the marker and child. |
| 6 | The base conforms to the child and its parent, rejects adding either, and still lists exactly the marker and child. |
| 7–8 | The leaf does not conform merely because its superclass does. It can add the child itself, now conforms to the parent too, and lists just the child. |
| 9–10 | The unrelated peer can add the parent without acquiring child conformance or changing the other classes' lists. |

Every nonempty list is checked for a nil terminator and freed by the caller. Membership comparisons do not depend on list order. The C function `class_conformsToProtocol` checks protocol inheritance but not superclass adoption; do not substitute `+[NSObject conformsToProtocol:]`. The probe deliberately does **not** call `class_addProtocol(liveClass, nil)`: objc4 does not reject that input before attaching the protocol pointer. See Apple's [conformance search](https://github.com/apple-oss-distributions/objc4/blob/fb265098298302243cd7eeaa1f63f0ba7786dd9a/runtime/objc-runtime-new.mm#L5974-L5994), [copy implementation](https://github.com/apple-oss-distributions/objc4/blob/fb265098298302243cd7eeaa1f63f0ba7786dd9a/runtime/objc-runtime-new.mm#L6508-L6538), and [addition implementation](https://github.com/apple-oss-distributions/objc4/blob/fb265098298302243cd7eeaa1f63f0ba7786dd9a/runtime/objc-runtime-new.mm#L8544-L8566).

## Reproduce the executable

From the repository root, with Debian Clang/LLD 19.1.7 and the [pinned 10.12 SDK](../darwin-cli/README.md#rebuild-and-check):

```bash
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/add-protocol-fixture
for run in one two; do bash fixtures/darwin-add-protocol/rebuild.sh "$sdk" "$out/$run" || exit 1; done
sha256sum fixtures/darwin-add-protocol/add-protocol.macho "$out"/{one,two}/add-protocol.macho
llvm-objdump-19 --macho --section-headers --dylibs-used --bind --lazy-bind "$out/two/add-protocol.macho"
```

Two separate builds matched the included x86_64 Mach-O byte for byte: **14,472 bytes**, SHA-256 `4ff2d6ff6251957498c578e55f7b25304bb6bf7c5318d920c12dc161d535d3c0`. `__objc_classlist`, `__objc_protolist`, and `__objc_protorefs` each contain three pointers. Lazy imports are `class_addProtocol`, `class_conformsToProtocol`, `class_copyProtocolList`, `objc_getClass`, `objc_getProtocol`, `free`, and `puts`. These build and inspection checks do not execute the guest.

## Concurrent property and protocol registration

On Linux x86_64, run the [metadata worker check](check-metadata-worker.c) from the repository root:

```bash
out=.amp/in/orb-backup/metadata-worker/check-build
mkdir -p "$out"
source scripts/darwin-providers.sh
build_darwin_providers "$out"
clang -O2 -Wall -Wextra -Werror -pthread fixtures/darwin-add-protocol/check-metadata-worker.c -o "$out/check"
timeout 20 "$out/check" "$out/libobjc.bin" "$out/libsystem.bin" fixtures/darwin-add-protocol/add-protocol.macho
```

The check maps the guest provider bytes and this fixture's class and protocol metadata. Two pthreads run registration on the guest main and worker stack ranges. Over 512 rounds they alternate between adding the same property and protocol (exactly one winner each) and adding different ones (both must survive). A third thread checks names, copied encodings, conformance and null-terminated, duplicate-free snapshots during registration. With the `GCD2` marker cleared and no queue page mapped, the check also verifies sequential registration and duplicate refusal. This exercises the provider, not Space's loader or worker scheduler.
