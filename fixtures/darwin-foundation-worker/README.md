# Shared Foundation readers: what is safe, and what still blocks the worker

`main.macho` and `worker.macho` are macOS 10.12 SDK builds of [readers.m](readers.m).
Both look up a key in an immutable dictionary. Comparing the key calls back
into the same dictionary to read the stored value. Once both the client and
dictionary release the value, its `dealloc` must have run exactly once.

* **Main:** `darwinrun readers` prints `Foundation reentrant reader: PASS` and
  exits 0. Before the reader fix, the same client exited 127 inside the nested
  lookup. The `mutate` argument instead asks a mutable dictionary's comparison
  callback to remove a key during iteration. It prints `Foundation: nested
  mutation` and exits 127 without performing the removal. Run this refusal
  control on Space only.
* **Worker:** requests the global dispatch queue, checks `currentThread` vs.
  `mainThread`, and rendezvous occurs *inside* both equality callbacks. This
  client must currently produce only `darwin: unresolved symbol or unsupported
  fixup` before entry. It is a future positive gate, not evidence of a working
  Foundation dispatch worker. Linkage includes libSystem, libobjc, Foundation,
  and CoreFoundation (the SDK ordinal for `NSDictionary`).

`bash rebuild.sh /path/to/MacOSX10.12.sdk output-dir` verifies both Mach-Os
byte for byte with Clang/LLD 19. In QEMU package record 20 with libSystem (21),
Foundation (23), libobjc (24) and CoreFoundation (29). For the XML variant
use `foundation-xml.bin` for record 23 and add `43:xml.bin`. Test both: the
worker must stay refused even with the newer images.

## Concurrent proof without changing loader admission

On Linux x86_64 the following runs the actual flat Foundation images; the
XML case also maps the actual XML2 Expat provider and its 256 KiB private
heap. The adapters implement the client callbacks, guest allocation and file
IO, not Foundation methods or XML parsing. No Space kernel worker is involved.

```sh
f=fixtures/darwin-foundation-worker
out=.amp/in/orb-backup/foundation-shared   # contains the built provider .bin files
clang-19 -no-pie -fno-pie -pthread -O2 -Wall -Wextra -Werror \
  "$f/check-readers.c" "$f/host-abi.S" \
  -Wl,--wrap=calloc,--wrap=free,--section-start=.test_system=0x50000000,--section-start=.test_objc=0x50003000 \
  -o "$out/check-readers"
timeout 15 "$out/check-readers" "$out/foundation.bin"
timeout 15 "$out/check-readers" "$out/foundation-xml.bin" "$out/xml.bin" \
  'fixtures/darwin-xml-document/Feed #1.xml' fixtures/darwin-xml-document/Malformed.xml
```

Each thread retains the same dictionary. On each of 1,024 reads, both make a
nested lookup, then wait for each other inside the outer key callback. The
last owner must release the child exactly once. A separate barrier forces
both default-center allocations to finish before either candidate can be
published. Both callers see one center; the unused state is freed. For XML,
two 64 KiB pthread stacks repeatedly parse one valid and one malformed file
through Foundation. Only the XML2 call holds the byte at GCD2 queue offset
`0x103`; file operations, URL/path callbacks and result allocation run outside
it. Earlier libSystem images have no queue page and skip the lock.

## Why the whole image is still main-only

| State | Status |
| --- | --- |
| `NSThread` identity and dictionaries | Already context-specific. `___error` identifies main or worker. Main and worker slots publish complete candidates, dropping the loser outside the arena lock. [Separate provider check](../darwin-thread/README.md#gcd2-worker-identity) covers worker-first initialization. The two stacks are distinct; the worker identity slot is in the queue page, not on its stack. |
| Owned arrays, enumerators, dictionaries, `NSError`, `NSXMLDocument` | Retain/release now atomically claim final teardown. This does not make sharing a mutable array or an enumeration cursor without coordination safe. Dictionary readers can overlap, including from guest equality callbacks. A conflicting writer is refused, not spun on across a guest callback. Callers synchronize mutations and keep objects alive for a call. |
| Notification centers | The default center now atomically publishes a fully initialized permanent state and frees any losing allocation. Registration, removal, the reusable notification pool, and observer lifetime during concurrent delivery still lack a safe snapshot and retirement protocol. Saving an ID is not an ownership reference. |
| XML documents | Foundation serializes its calls into XML2's private parser heap. XML2 itself declares no worker ABI. Concurrent queries on the *same* document can still both see an empty element cache slot, construct nodes and publish different identities. Node construction dispatches guest methods; do not wrap it in a lock. |
| Other shared objects | `NSAssertionHandler.currentHandler` returns one static object rather than looking in each thread's dictionary. Timer firing can borrow a target just as invalidation releases it. File-handle close/write and task/request replacement also have lifetime and callback races. Even a read of an immutable URL request's header field currently toggles its shared `busy` flag. |

No Foundation worker marker is emitted. Import-based class filtering would
not establish safety: a worker could reach other installed methods by ordinary
Objective-C lookup. CoreFoundation and other mapped providers still require
their own independent proofs.
