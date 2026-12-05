# Immutable CFArray with borrowed elements

`cfarray.macho` is an x86_64 macOS 10.12 SDK client. It uses the four
`CFArray` imports (`Create`, `GetTypeID`, `GetCount`, `GetValueAtIndex`) and
tests Space's bounded provider, not general macOS behavior. The fixture takes
no arguments. It prints `CFArray: PASS` and exits 0 on success.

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

## Rebuild and inspect

Use Clang/LLD 19.1.7 and the [sparse SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-cfarray/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/cfarray"
cmp fixtures/darwin-cfarray/cfarray.macho "$work/cfarray/cfarray.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/cfarray/cfarray.macho"
```

The executable is 13,400 bytes; SHA-256
`339e216dbcb5fe8c4ac512843b3018bd268b23f47988c3e610e8fa6560b9e73e`.
It links CoreFoundation and libSystem only. The `cfarray` block in
`scripts/check-foreign-syscalls.sh` checks the complete command transcript for
two launches in one boot, including both exit statuses.
