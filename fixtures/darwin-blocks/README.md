# Darwin C Blocks and heap client

`blocks.macho` is a normally linked x86_64 macOS 10.12 PIE. It uses the SDK's
`Block.h` and libSystem; no replacement allocator, hand-built Block literal or
custom entry point is linked into it.

| Arguments | Expected stdout (each line ends in LF) | Exit |
| --- | --- | --- |
| none | `Darwin blocks: PASS` | 0 |
| `oversized` (bounded guest heap) | `Darwin blocks: oversized refused` | 0 |
| `pressure` (negotiated `HEP1`) | empty | 0 |
| `legacy` (no second pool) | empty | 0 |
| `byref` (unsupported guest capture) | empty | 127 |
| `leave` (run twice in the same boot) | `Darwin blocks: heap left dirty` on each run | 0 on each run |
| any other arguments | empty | 12 |

The no-argument path keeps 79 marked bytes live across 64 allocations of 221
bytes. It alternates `malloc(221)` with `calloc(17, 13)`, checks 16-byte
alignment, checks every calloc byte before writing, dirties every buffer before
freeing it, and verifies the live marks. It checks that `calloc(SIZE_MAX / 2 + 2, 2)`
fails rather than allocating the wrapped size of two bytes. Only 300 requested
bytes are live at once; cumulative demand exceeds one page, so frees must make
space available without any requirement to return a specific address.

Next, each of 128 rounds copies a scalar-capturing stack Block and an outer
stack Block that captures a *second stack Block*. Both creating functions
return before invocation. The client overwrites 512 bytes of stack, invokes
both, copies both heap references again, releases the first ownership of each,
then creates competing copies with different captures. It overwrites the stack
again, checks all four results and releases each remaining reference. With
retain-on-copy semantics at most six Block allocations are live: two scalar,
two inner and two outer, or 224 payload bytes. Repetition tests reclamation on
a bounded heap without relying on the contents of freed storage.

`oversized` clears `errno`, requests 8,192 bytes, and requires both `NULL` and
`errno == ENOMEM` before re-running the heap checks. On a
normal host an 8,192-byte allocation may succeed: the client frees it and exits
11 without printing anything. This mode does not require native macOS to
enforce Space's heap limit.

`byref` calls `Block_copy` on an ordinary SDK Block that mutates a `__block
int`. The current guest provider must terminate during the copy because it
does not support byref forwarding. If `Block_copy` returns, even with `NULL`,
the client calls `exit(14)` immediately, before any dispose helper can run.
No client path returns 127; no `byref` path prints a success marker.

`leave` allocates 3,072 bytes, fills every byte with `0xa5`, and exits without
freeing them. Run it twice as separate activations in one boot. Two live
allocations of this size cannot fit in a 4,096-byte heap, so two successes
check that space becomes available again between activations. The result
does not by itself prove that the loader scrubbed the old payload bytes.

`pressure` keeps 3,840 marked bytes live, fills the 2,048-byte overflow pool,
requires `ENOMEM` for one more byte, then frees the overflow allocation and
checks `calloc` clears all 2,048 reused bytes without changing the primary
allocation. Both pools are left occupied for the next launch. `legacy` checks
the second allocation fails with `ENOMEM` when the pool is not negotiated.

Nonzero exit statuses otherwise identify the failure: 1–5 Block creation,
invocation or ownership; 6 calloc overflow; 7–8 allocation or alignment;
9 calloc zero fill; 10 live-byte corruption; 13 output error; 15 `leave`
allocation failed; 16 oversized allocation returned `NULL` without `ENOMEM`.

## Rebuild and inspect

Use Debian Clang and LLD 19.1.7 with the [pinned macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check),
revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/darwin-blocks/rebuilt
bash fixtures/darwin-blocks/rebuild.sh "$sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --rebase --bind --weak-bind --lazy-bind "$out/blocks.macho"
llvm-objdump-19 --macho -d --section=__DATA,__const --section=__TEXT,__cstring "$out/blocks.macho"
```

The rebuild compares byte-for-byte against `blocks.macho` (14,048 bytes,
SHA-256 `b9ed75b6240b2fd7c418c432af8efeb2e4881897058c8e9219cf8fa44b063c84`).
`/usr/lib/libSystem.B.dylib` is the sole dylib. Inspected Mach-O bind symbols:

| Bind destination | Imports |
| --- | --- |
| `__DATA,__got` | `__NSConcreteStackBlock`, `___stack_chk_guard`, `dyld_stub_binder` |
| `__DATA,__data` | `_malloc`, `_calloc` |
| `__DATA,__la_symbol_ptr` (lazy) | `_exit`, `__Block_copy`, `___error`, `_puts`, `__Block_release`, `_free`, `_strcmp`, `__Block_object_assign`, `__Block_object_dispose`, `___stack_chk_fail` |

Mach-O `_exit` denotes C `exit(int)` and `___error` is the SDK's `errno`
accessor. The weak-bind stream is empty. The linked disassembly and
`__DATA,__const` show these literals:

| Stack literal | Flags | Literal size | Captured field at +32 | Helper field flag |
| --- | --- | ---: | --- | --- |
| Scalar / inner | `0x40000000` (signature) | 36 | 4-byte `seed` | no helpers |
| Outer | `0x42000000` (signature and copy/dispose) | 40 | inner Block pointer | 7 (`BLOCK_FIELD_IS_BLOCK`) |
| Byref | `0x42000000` (signature and copy/dispose) | 40 | byref cell pointer | 8 (`BLOCK_FIELD_IS_BYREF`) |

All descriptors have zero reserved and layout words and signature `i12@?0i8`.
The outer and byref descriptors have copy/dispose helper pointers at +16 and
+24. Each copy helper passes `&dst->capture`, `src->capture` and its field flag
to `__Block_object_assign`; each dispose helper passes `src->capture` and the
same flag to `__Block_object_dispose`.

The same C source passed the ordinary case on Linux with Debian
libBlocksRuntime 0.4.1; its supported byref copy returned, yielding exit 14
with no output. A host allocation harness checked that omitting `ENOMEM` yields
16, that `leave` dirties all 3,072 bytes, and that a second `leave` fails before
a reset and succeeds after it. These are source-level checks, not a Mach-O
guest run.
