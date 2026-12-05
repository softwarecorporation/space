# Immutable CFArray and CFBoolean singletons

`cfarray.macho` is an x86_64 C client built against the macOS 10.12 SDK.
With no arguments it tests Space's immutable arrays and both exported
Boolean constants, prints `CFArray + CFBoolean: PASS`, and exits 0. An extra
argument (`wrong-type` in the check) makes it pass a live array to
`CFBooleanGetValue`. Space terminates the guest with status 127 rather than
returning false. The SDK does not define this input. Neither mode uses
Objective-C `NSNumber` or preferences APIs.

The supported allocator argument is `NULL`. The callback table must be
`NULL` or version zero with every function pointer null. Elements are borrowed:
the array copies pointer values in order, not their contents or their ownership.
The six-element limit, refusal of out-of-range reads and 64 shared CF slots
are Space constraints, not SDK guarantees.

| Exit | Failed check |
| --- | --- |
| 1 | An empty array has a nonzero array type ID, count zero and no element at either −1 or 0. |
| 2 | A live CFData can coexist with arrays and has a different type ID. |
| 3 | A nonzero version or any one non-null callback field must refuse creation without invoking the supplied function. |
| 4 | A non-null allocator argument, seven elements, a negative count, or a null source with positive count must refuse creation. The allocator test uses a non-null sentinel, not a constructed CFAllocator. |
| 5 | All six pointers remain in order after overwriting the source, including duplicate CFData pointers. The array can be retained. |
| 6 | After dropping its Create reference the retained array survives 256 separate create/release cycles using a version-zero all-null callback table. Each live array has its own contents; indices −1 and count return `NULL`. |
| 7 | Releasing the arrays leaves the caller's CFData byte intact. |
| 8 | After the refusals and releases, a CFData and 63 arrays fill the 64 slots; one more creation must fail. |
| 9 | Releasing the caller's CFData frees a slot even though a live array contains its pointer. The fixture never dereferences the element after that release. |
| 10 | Writing the success line failed. |
| 11 | `kCFBooleanTrue` and `kCFBooleanFalse` must point to distinct, non-null objects. |
| 12 | `CFBooleanGetTypeID()` must be nonzero and distinct from the array and data type IDs. |
| 13 | With all 64 slots full, `CFRetain` must return each singleton unchanged. |
| 14 | After balancing those retains with `CFRelease`, both objects must still have the Boolean type ID and their respective true and false values. |
| 15 | The wrong-type call unexpectedly returned. |

## Rebuild and inspect

Use Clang/LLD 19.1.7 and the [sparse SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-cfarray/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/cfarray"
cmp fixtures/darwin-cfarray/cfarray.macho "$work/cfarray/cfarray.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/cfarray/cfarray.macho"
```

The executable is 13,648 bytes; SHA-256
`0409d3279022d7b7d4bb044b14ed0434c3726271e8c7750735cc1272f435d15b`.
It links CoreFoundation and libSystem only. The two Boolean constants are GOT
data imports; `CFBooleanGetTypeID` and `CFBooleanGetValue` are function imports.
The `cfarray` block in `scripts/check-foreign-syscalls.sh` checks the complete
transcript for three launches in one boot: success, wrong-type refusal, success.
