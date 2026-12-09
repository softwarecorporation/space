# Constructing Objective-C instances in caller-owned storage

`construct-instance.macho` is a non-ARC, x86-64 macOS 10.12 SDK client. On a
runtime that implements the tested calls, `./construct-instance.macho` (or
`darwinrun construct` with this binary selected in Space) prints exactly
`objc_constructInstance: PASS` and exits 0. A failed default-run check exits 1–13 without
printing the marker.

The [SDK contract](https://github.com/phracker/MacOSX-SDKs/blob/041600eda65c6a668f66cb7d56b7d1da3e8bcc93/MacOSX10.12.sdk/usr/include/objc/runtime.h#L837-L852)
requires well-aligned, zero-filled storage of at least `class_getInstanceSize(cls)`
bytes. Success returns that address; a null class or null address returns `nil`.
The caller provides two separate 16-byte-aligned static buffers in writable
`__DATA,__bss`. Each has a canary immediately before the object and another at
the runtime-reported size. No allocator supplies these objects, and the
`+alloc` and `-init` overrides must never run.

The [client](construct-instance.mm) constructs a plain object, then tests a leaf
whose base and leaf classes each contain a C++ ivar. Clang emits a distinct
`.cxx_construct` and `.cxx_destruct` for each class. The client does not call
these methods itself. It uses `method_setImplementation` to replace only the
leaf constructor with an `id (id, SEL)` function that returns `nil`. The
observed order must be **base constructor → replacement → base destructor**.
The replacement checks its receiver and selector; the base destructor must see
the same C++ member address as the base constructor. A missing or repeated
destructor, or destruction of the unconstructed leaf, fails the trace.

After the call returns `nil`, the client checks the canaries, restores the
original IMP, and zeroes the same caller-owned region. The second construction
must succeed at that address, run both original constructors base-first, and
return their distinct ivar values through normal method dispatch. The plain
and leaf counters remain independent; `object_getClass` checks identity
without assuming a particular `isa` encoding. The successful objects live to
process exit. This does not test general deallocation or exception unwinding.

The null and success cases use the public SDK contract. The replacement probes
Space's handling of a failing ObjC2 compiler hook; that hook is not a public SDK
callback. The separate `misaligned` case passes a zero-filled writable buffer
offset by one byte, with enough room for the whole object. The SDK requires
aligned storage, so **do not run this lane as a macOS oracle**. Space is
expected to terminate the activation (127); a return from the call exits 15
instead. No case passes a short, read-only, or nonzero object region.

## Rebuild and inspect

Use Debian Clang/LLD 19.1.7 and the [pinned 10.12 SDK](../darwin-cli/README.md#rebuild-and-check).
From the repository root:

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/construct-instance-rebuild
for run in one two; do
  bash fixtures/darwin-construct-instance/rebuild.sh "$sdk" "$out/$run" || exit 1
done
llvm-nm-19 -m "$out/two/construct-instance.macho" | grep -F .cxx_
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/two/construct-instance.macho"
```

Each rebuild compares against the checked-in executable (15,552 bytes, SHA-256
`5f4780764f695ab3f5a27b02c6d368d951f0553439558eec6b91a7f9b8f7f4c4`). Its
only libraries are libobjc and libSystem; no libc++, C++ exception runtime,
or Foundation framework is needed.

## Space execution

Select this executable as boot record 20, libSystem as 21 and libobjc as 24.
In one QEMU boot with the construction-enabled provider:

| Space command | Guest stdout | Process exit |
| --- | --- | ---: |
| `darwinrun construct` | `objc_constructInstance: PASS` | 0 |
| `darwinrun construct misaligned` | none | 127 |
| `darwinrun construct` | `objc_constructInstance: PASS` | 0 |

## Original-provider control

With libobjc and libSystem rebuilt from Space `06d05bb31a63` and packed into
boot records 24 and 21 respectively, the loader refused this executable
(record 20) before entry:

```text
space> darwinrun construct
darwin: unresolved symbol or unsupported fixup
space> halt
```

That libobjc does not export `_objc_constructInstance`. The same kernel and
providers ran the [NSObject fixture](../darwin-objc-root/) to process exit 0.
The refusal is a Space loader result, not an execution of the client on macOS.
