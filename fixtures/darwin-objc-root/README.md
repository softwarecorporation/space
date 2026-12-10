# SDK NSObject construction and identity

`root.macho` is a non-ARC x86_64 macOS 10.12 console executable. [Its source](root.m)
subclasses the SDK's `NSObject` (`<objc/NSObject.h>`); it does not declare a
replacement root or link a framework implementation. It sends `+alloc`, `-init`,
and inherited `+new` as ordinary messages. The latter is how Spectacle constructs
its registry and JSContext; this fixture does not run either class.

With this binary selected in the Space boot image:

| Space command | Expected output, in order, exit 0 |
| --- | --- |
| `darwinrun root` | `NSObject alloc/init: PASS`<br>`NSObject construction and identity: PASS` |
| `darwinrun root arena` | `NSObject arena: PASS` |

Both paths allocate three distinct objects: `WideRootProbe` (72 bytes), its
superclass `RootProbe` (16), and `NSObject` (8). All three must return themselves
from `init`. The two subclasses must dispatch `tag` differently and return zero
for all newly allocated ivars; writes to inherited and subclass ivars must stay
independent. A failure returns status 1–7 before printing anything.

On the default path, `[WideRootProbe new]` must return a fresh instance with
zeroed state. `[RedirectAllocProbe new]` then exercises **both substitutions**:
the `+alloc` override receives the requesting class and returns a preallocated
`RedirectInitProbe`; that object's `-init` returns the earlier `RootProbe`.
The fixture checks both receivers, exactly one call to each override, and that
`+new` returns the last object, not the intermediate one (statuses 16–18).

The SDK identity calls must agree on the instances, classes, and metaclasses of
`WideRootProbe`, `RootProbe`, and `NSObject` (19–24). The root class has no
superclass; the root metaclass has the root class as its superclass and itself
as its `isa`. Status 25 checks the SDK's documented nil cases: a nil object has
no class, `Nil` has no superclass and an empty class name, and an unknown class
name has no metaclass.

Any extra argument also checks **Space-specific** behavior. The client compares
the three raw `isa` words with `objc_getClass`, checks alignment, and fills
the launch arena. After the initial allocations, 3952 bytes remain; 49 more
wide objects fit, but a 50th must return nil without consuming the last 32
bytes. Two small objects use those bytes; every further allocation must return
nil and leave earlier objects intact (8–14). Inherited `+new` must also return
nil once the arena is exhausted (15).
This mode is not an expectation for Apple's allocator or packed `isa`.
Neither path exercises class realization, weak references, autorelease, or
object reclamation.

## Graphical instance storage

[The graphical SDK client](graphical.m) imports AppKit and uses the real SDK's
Objective-C, Foundation and CoreFoundation interfaces. `darwinrun graphical
large` allocates 47 1024-byte instances, checks that a 48th returns nil, then
uses the remaining space for a Foundation dictionary, a weak target and a
CF-bridged number after filling the CF slot pool. It checks the upper objects'
CF types, a synthesized property, a zeroed weak ivar, the last 16-byte slot,
and `write` from the last payload byte, but not from either end of the count
table or GHP1 metadata. A second launch must start with zeroed storage and
fresh counts. `extended` and `legacy` exercise the 16 and 4 KiB layouts.

The split layout uses four or twelve private RW/NX pages for instances, then
one or three pages for their counts. The 48 KiB profile requires libobjc bit
18 and `INS2` in each selected Foundation and CoreFoundation in addition to
the original negotiation. The u32 at `0x4fffffc0` is the exclusive instance
end and first count; a stock INS1 loader leaves it zero.
Class metadata, framework-owned slots, weak records and autorelease pools stay
at their prior addresses. The loader publishes `0x60800000` in the read-only
launch directory at `0x4fffffc8` only for a selected AppKit, libobjc feature
bit 16, and `INS1` in **each selected** Foundation (header offset `0x60c`)
and CoreFoundation (`0x984`). Otherwise the directory word is zero and the
legacy arena fits three such instances. Neither allocation mode recycles
disposed addresses during a launch.

`python3 fixtures/darwin-objc-root/check-graphical.py KERNEL PROVIDERS OUT`
checks each missing INS2 or INS1 advertisement separately and runs the console client with
AppKit packaged but not selected. `PROVIDERS` contains `libsystem.bin`,
`libobjc.bin`, `foundation.bin`, `corefoundation.bin` and `appkit.bin`.

The same check packages 20 generated files with the separate
[`graphical-heap.c`](graphical-heap.c) client. It holds 24 KiB of file data
across simultaneous malloc runs and reads the 5,679-byte file across a page
boundary. It checks exhaustion, release in alternating order, full-pool reuse,
relaunch after a dirty exit, and refusal of an interior free. The metadata page
and the byte beyond the payload are not valid syscall buffers. Dropping any
one of the malloc-specific libSystem, libobjc or CoreFoundation advertisements
leaves only the original pools, without changing the instance-arena contract.

The `small` mode occupies both legacy pools before holding 2,048 allocations
of 1–16 bytes each. With alternating slots freed, a 17-byte request must fail
despite 16 KiB free: allocations cannot span a live slot. Freeing the rest
must allow a single 32 KiB allocation. The next launch checks that both the
dirty payload and its run descriptors were cleared.

## Rebuild and inspect

Use Clang and LLD 19.1.7 and the [10.12 SDK checkout](../darwin-cli/README.md#rebuild-and-check)
at `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. The graphical client also
needs the SDK's framework headers and stubs. From the repository root:

```bash
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/objc-root-rebuilt
for run in one two; do bash fixtures/darwin-objc-root/rebuild.sh "$sdk" "$out/$run" || exit 1; done
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind --objc-meta-data "$out/two/root.macho"
```

Each run compares all three rebuilt executables byte-for-byte with the tracked Mach-Os.

| File | SHA-256 |
| --- | --- |
| `root.m` | `8c87632b83b1d17be8555a20856fb0f3786a48907d81915989be356ff640f382` |
| `root.macho` (19,984 bytes) | `81d923f4b577a72ff6d97286548587e5addb3671b74c0dc7fe2847eccd0085ba` |

`-fno-objc-convert-messages-to-runtime-calls` keeps `alloc` as a message
instead of replacing it with the separate `objc_alloc` ABI.
The link line places `-lobjc` first and uses unmodified SDK stubs; there is no
post-link import rewriting.

| Library ordinal | Ordinary binds | Lazy binds |
| --- | --- | --- |
| 1: `/usr/lib/libobjc.A.dylib` | `_OBJC_CLASS_$_NSObject`, `_OBJC_METACLASS_$_NSObject`, `_objc_msgSend`, `__objc_empty_cache` | `_objc_getClass`, `_objc_getMetaClass`, `_object_getClass`, `_class_getName`, `_class_getSuperclass` |
| 2: `/usr/lib/libSystem.B.dylib` | `dyld_stub_binder` | `_puts` |
