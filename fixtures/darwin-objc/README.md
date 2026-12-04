# Foundation insets and Objective-C class dispatch

`objc.macho` is an x86_64 macOS 10.12 console executable, cross-built from
[objc.m](objc.m) without ARC. It uses the SDK's `NSGeometry.h`, Foundation,
libobjc and libSystem link stubs; no framework implementation is embedded.

On an x86_64 Mac, run `./fixtures/darwin-objc/objc.macho`. Success prints
`Foundation and ObjC: PASS` followed by LF and returns 0. On failure the
client prints nothing and returns the number of the failing check:

| Status | Check |
| --- | --- |
| 1 | Inset `(-4, 9, 12, 5)` by `(2.5, -1)` to get `(-1.5, 8, 7, 7)`. |
| 2 | Inset the same rectangle by `(-2, 4)` to get `(-6, 13, 16, -3)`. |
| 3 | The root's `+tag` returns 11; its subclass's override returns 29. |
| 4 | Send `+combine:with:offset:` to the root with `(7, -3, 2)`; expect 57. |
| 5 | Send the inherited method to the subclass with `(-2, 5, 6)`; expect 10. The nested `[self tag]` must still select the subclass override. |
| 6 | Send the same three-argument selector to a nil class receiver; expect integer zero. The volatile load keeps this send in the binary. |
| 8–9 | Both `objc_getClass` and `objc_lookUpClass` must return the class object named `InsetProbe` (8) or `DerivedInsetProbe` (9), as returned by `[InsetProbe identity]` and `[DerivedInsetProbe identity]`. |
| 10–11 | Both functions must return `Nil` for an absent name (`NoSuchInsetProbe`, 10) and for a case mismatch (`derivedInsetProbe`, 11). |
| 12 | With `DerivedInsetProbe` as the first argument, both functions must resolve that name from the launch stack to the same class object as the literal. |
| 13 | Send `+superProbe:with:offset:` to the dynamically looked-up subclass with `(4, -3, 7)`. Its override calls `[super superProbe:-a with:b offset:c]` and adds 100; the root implementation receives `(-4, -3, 7)` with the subclass as `self`. Expect `100 + 29 - 20 + 9 + 7 = 125`. |
| 14 | `LeafInsetProbe` inherits the same override but its `+tag` returns 43. The super send must still start at `InsetProbe`'s metaclass and pass the leaf as `self`, giving 139. Starting at the receiver's superclass re-enters the override with negative `a`; its guard returns -1 instead of recursing, yielding 99. |
| 15 | Send the rect selector to the looked-up subclass. Its override negates the first argument, sends to super, then subtracts 0.25 from the returned width. Expect `(10, 6.5, 40.75, 16.25)`. |
| 16 | Send the same selector and arguments to the leaf. It inherits the override; the root's `[self tag]` must see the leaf (43, not 29), changing only `x`. Expect `(24, 6.5, 40.75, 16.25)`. |

If `argv[1]` is exactly `missing` or `missingrect`, the client instead sends
`+missingMethod` (void) or `+missingRect` (32-byte `NSRect`), respectively,
to `DerivedInsetProbe`. Neither selector has an implementation. The Space libobjc provider
should terminate this client with status **127**, without a PASS line. If the
message returns, `main` returns **7** to distinguish an incorrect lookup from
controlled termination. Launch the same binary again with no arguments and
expect the PASS line and status 0. Status 127 is a Space policy, not a macOS
Objective-C guarantee.

The rectangle checks compare **stored** fields `(x, y, width, height)`. Unlike
`CGRectInset`, `NSInsetRect` does not return a null rectangle when insetting
moves the sides past one another. An independent [PyObjC test against Cocoa](https://github.com/ronaldoussoren/pyobjc/blob/d21a4945f90235870a664b1fd1c480450786e5e7/pyobjc-framework-Cocoa/PyObjCTest/test_nsgeometry.py#L118-L130)
also expects a negative stored height. The Objective-C checks cover class
messages only; they do not require instance allocation, retain/release,
forwarding, or category implementations.

### Structure-return ABI

Checks 15 and 16 exercise the x86_64 structure-return convention needed by
Spectacle's `toRect`; they do not run Spectacle. Clang emits the calls from
Objective-C message expressions. For the first send, `%rdi` points to the
32-byte result, `%rsi` holds the receiver and `%rdx` holds the selector.
`%ecx`, `%r8d`, `%r9d` carry `(5, 11, -3)`; `%xmm0`–`%xmm2` carry
`(-2.5, 7.25, 4.5)`; the two stack arguments are `(6, -9)`. The super send
replaces the receiver argument with an `objc_super *` and negates `%ecx`.
If lookup starts at the receiver's superclass rather than the lexical
superclass, the leaf re-enters the override with `-5`; the guard returns a
zero rect instead of recursing.

## Rebuild

From the repository root, use Clang and LLD 19.1.7 (Debian `19.1.7-3+b1`).
Start with the [10.12 SDK checkout used for ppt](../darwin-cli/README.md#rebuild-and-check)
at commit `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`, then add the frameworks:

```bash
work=.amp/in/orb-backup/apple-cli
git -C "$work/apple-sdks" sparse-checkout add \
  MacOSX10.12.sdk/System/Library/Frameworks/{CoreFoundation,CoreGraphics,Foundation}.framework
bash fixtures/darwin-objc/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/objc"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind --objc-meta-data "$work/objc/objc.macho"
llvm-objdump-19 --macho -d "$work/objc/objc.macho" | grep -E 'callq.*_objc_msgSend(Super2)?_stret'
```

The script compares the result byte-for-byte with the included binary
(19,096 bytes, SHA-256 `586cd60a310e3564576e6bdb19998210d418c1cf2994635fc91c3a34bd2bd90b`).
The disassembly shows `callq` to the `_objc_msgSendSuper2_stret` stub at
call site `0x100000b46` (subclass override), and to the `_objc_msgSend_stret`
stub at `0x100000ec5` (missing selector), `0x100000ffa` (subclass), and
`0x100001079` (leaf). Addresses are before slide.

| Library ordinal | Imports in the executable |
| --- | --- |
| 1: Foundation | `_NSInsetRect` (lazy) |
| 2: libobjc | `_objc_msgSend` (GOT), `_objc_getClass`, `_objc_lookUpClass`, `_objc_msgSendSuper2`, `_objc_msgSend_stret`, `_objc_msgSendSuper2_stret` (lazy), `__objc_empty_cache` (six class/metaclass data pointers) |
| 3: libSystem | `_puts` (lazy), `dyld_stub_binder` (GOT, added by the linker) |
