# Compiler-emitted object property accessors

`legacy.m` uses synthesized atomic retain and copy properties. Clang's 10.7
deployment target emits the same six-argument `objc_setProperty` ABI as
Sparkle's `-[SUAppcast setDownloadFilename:]`: offset in RDX, value in RCX,
atomic and copy in R8B and R9B. The inherited getter passes the offset in
RDX and atomic in CL. `main.m` targets 10.12: its synthesized setters call
`objc_setProperty_atomic`, `objc_setProperty_atomic_copy` and
`objc_setProperty_nonatomic_copy` with value in RDX and offset in RCX
instead. Both units use the 10.12 SDK. No Space-specific library is linked
into the executable.

```sh
bash fixtures/darwin-property-accessors/rebuild.sh /path/to/MacOSX10.12.sdk /path/to/output
```

Pack `accessors.macho` as record 20, libSystem as 21 and libobjc as 24. Feed
the `darwinrun` commands in [expected.txt](expected.txt) to the Space shell
in order. Compare the serial transcript beginning at the first command and
ending at `space> halt` against that file. With the earlier, weak-storage-only
provider, the executable instead refuses to bind before entering `main`.

The client checks inherited ivars on a subclass. The nonatomic load is a
borrow. The atomic load takes a reference before unlocking and autoreleases
it in the caller's pool; the caller can retain the result beyond pool drain.
The worker test keeps its result alive while main replaces the slot. The
parallel test races 48 replacements against loads and counts final releases.
The `optimized` case assigns one source to both modern atomic properties,
mutates and releases it, then checks the retained identity and a distinct
unchanged copy. After draining getter borrows, each clear must destroy
exactly one object, even after assigning the same source twice to `owned`.

Copy setters call the selected guest `copyWithZone:` or `mutableCopyWithZone:`
with a nil zone. The fixture checks a distinct snapshot, an identity copy
that retains itself, reentry from copy and dealloc, and nil returned by an
exhausted copy allocator. Nil clears the slot and releases the old value;
a missing or ABI-incompatible copy method is not equivalent to returning nil.

This subset operates on pointer-sized object ivars of counted root allocations.
Custom retain/release, a custom autorelease on the atomic return path, class
values, changing isa with offset zero, non-object or out-of-bounds slots, and
retired receivers are refused. Reading isa with offset zero is supported. It
does not provide Block copying, forwarding, exception unwinding through a
copy callback's flat provider caller, or ownership for foreign storage. Like
this provider's `objc_autoreleaseReturnValue`, returning a non-nil atomic
borrow requires an explicit pool; it does not use `NSUserDefaults`' separate
unpooled return convention.
