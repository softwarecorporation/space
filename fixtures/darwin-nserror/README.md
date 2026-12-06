# NSError construction and user info

Run `fixtures/darwin-nserror/nserror.macho check` and, separately,
`fixtures/darwin-nserror/nserror.macho unsupported` on macOS. Select the same
unmodified binary as the Space Darwin guest and pass the same arguments.

| Argument | Platform | Expected client stdout | Exit |
| --- | --- | --- | ---: |
| `check` | macOS and Space | `NSError: PASS` followed by LF | 0 |
| `unsupported` | macOS | `NSError recoveryAttempter returned` followed by LF | 90 |
| `unsupported` | Space | empty; the guest must terminate at the unsupported send | 127 |
| missing, extra or unknown arguments | either | empty | 64 |

The same binary passed `check` on macOS 27.2 and Space under QEMU. On Space,
`check`, `unsupported`, then `check` returned 0, 127, then 0 in one boot.
On macOS the unsupported probe printed the return marker and exited 90.
The client does not write to stderr. `unsupported` uses the same factory construction as
`check`, verifies the receiver is non-nil, then sends `-recoveryAttempter`.
The macOS marker means the send returned, not that it returned a non-nil object.

`check` keeps two errors live. `+errorWithDomain:code:userInfo:` receives
`org.example.fold` and −4294967279; `-initWithDomain:code:userInfo:` receives
`org.example.seal` and 17. The codes have identical low 32 bits. Both getters
must preserve the signed `NSInteger` and each domain must yield its expected
UTF-8 bytes after both constructors have run.

Each caller provides an immutable two-entry `NSDictionary` and releases its
own retain after construction. The client reads both entries back from each
error's `userInfo`, including `NSLocalizedDescriptionKey`. Each error's
`localizedDescription` must give its own custom text. An immutable dictionary
may be its own copy: the test checks contents, not the address of the copy
or whether a particular copy method was called. It makes no assertion about
nil user info or the fallback description.

A failed `check` exits without printing: 1 for factory construction, 2 for the
second input dictionary, 3 for a missing or reused error instance, 4 for codes,
5 for domains, 6 for dictionary counts, 7 for stage values, 8 for description
key values, or 9 for localized descriptions. Exit 10 means writing the pass
line failed. `unsupported` exits 1 without output if construction fails.

## Rebuild and inspect

Use Clang and LLD 19.1.7 with the
[pinned macOS 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect):

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-nserror/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/nserror-rebuild"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/nserror-rebuild/nserror.macho"
```

The rebuild compares the thin x86_64 PIE byte-for-byte with `nserror.macho`.
It imports `_objc_msgSend` from libobjc; `_OBJC_CLASS_$_NSError` and
`_NSLocalizedDescriptionKey` from Foundation; `_OBJC_CLASS_$_NSDictionary`
and `___CFConstantStringClassReference` from CoreFoundation; and `_puts`,
`_strcmp` and `dyld_stub_binder` from libSystem. No Space code is linked.
