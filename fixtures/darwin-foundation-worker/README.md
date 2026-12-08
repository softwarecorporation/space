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
* **Observer retirement:** [retire.m](retire.m) unregisters itself during a
  selector callback, drops the last client reference, and posts again. The
  nested post must not deliver; `dealloc` must run exactly once, after the
  callback returns; the retained notification still has its original name.
  In QEMU `darwinrun retire` exited 3 (premature deallocation) on the earlier
  plain and XML images. Both new images print `Foundation observer retirement:
  PASS` and exit 0 on repeated launches.

`bash rebuild.sh /path/to/MacOSX10.12.sdk output-dir` verifies all three Mach-Os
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
  -Wl,--wrap=calloc,--wrap=free,--wrap=malloc,--section-start=.test_system=0x50000000,--section-start=.test_objc=0x50003000 \
  -o "$out/check-readers"
timeout 15 "$out/check-readers" "$out/foundation.bin"
timeout 15 "$out/check-readers" "$out/foundation-xml.bin" "$out/xml.bin" \
  'fixtures/darwin-xml-document/Feed #1.xml' fixtures/darwin-xml-document/Malformed.xml
```

Each thread retains the same dictionary. On each of 1,024 reads, both make a
nested lookup, then wait for each other inside the outer key callback. The
last owner must release the child exactly once. A separate barrier forces
both default-center allocations to finish before either candidate can be
published. Both callers see one center; the unused state is freed.

The driver also forces removal and slot reuse during an observer's callback,
checks that the removed observer survives dropping its last client reference,
and reads a retained notification after the other thread posts a different
one. The timer test invalidates a one-shot before `-fire` can retain its target
and, separately, inside the action. Neither a second fire nor invalidation
can destroy the target or info underneath the first fire. Two owners of an
immutable request rendezvous inside 128 case-insensitive header lookups each.

For XML run the driver with both the old `XML2` and the new `XML2` bearing
`XMW1` at offset 4084. Two 64 KiB pthread stacks parse valid and malformed
files simultaneously. Legacy XML2 uses a caller-side lock at GCD2 offset
`0x103` (absent in single-context libSystem). XMW1 protects the heap in the
parser entry itself; the test leaves `0x103` locked throughout that run to
catch accidental use. Neither the v2 symbol nor the tree ABI changes. The
driver then forces two cold queries against the *same* document to allocate
their text before either can publish. Both see the same two elements, both
losing allocations are freed, and an attribute survives document release.

## Why the whole image is still main-only

| State | Status |
| --- | --- |
| `NSThread` identity and dictionaries | Already context-specific. `___error` identifies main or worker. Main and worker slots publish complete candidates, dropping the loser outside the arena lock. [Separate provider check](../darwin-thread/README.md#gcd2-worker-identity) covers worker-first initialization. The two stacks are distinct; the worker identity slot is in the queue page, not on its stack. |
| Owned arrays, enumerators, dictionaries, `NSError`, `NSXMLDocument` | Retain/release now atomically claim final teardown. This does not make sharing a mutable array or an enumeration cursor without coordination safe. Dictionary readers can overlap, including from guest equality callbacks. A conflicting writer is refused, not spun on across a guest callback. Callers synchronize mutations and keep objects alive for a call. |
| Notification centers | Posts pin the original registration records and their names. Removal unlinks the exact record and, if delivery was claimed, pins the caller's still-live observer until the record retires. Registration itself does **not** retain the observer. Notice slots cannot be reused while retained. **Not supported:** losing the last observer owner without explicit removal. That needs a zeroing weak reference with an atomic load-and-retain coordinated with libobjc finalization, not an ordinary retain of a stale pointer. |
| XML documents | A cold query copies the selected fields. Under the shared object-arena reservation lock it publishes exactly one complete set of private immutable node, attribute and string views. A losing query consumes no arena space and frees its text buffer. Published wrappers and text live until launch reset, not document release. Query arguments and result-array methods still dispatch outside that lock. |
| Timer and request | An active fire pins the timer, target and info across IMP lookup and the action. Invalidation prevents future fires immediately; the last active fire releases detached children after unlocking. The `userInfo` result outside a fire is borrowed; callers must coordinate invalidation while using it. Immutable request copies and lookups do not mutate the source after publication; mutable requests still require external synchronization. |
| Other shared objects | `NSAssertionHandler.currentHandler` returns one static object rather than looking in each thread's dictionary. File-handle close/write and task property replacement still have lifetime and callback races. |

No Foundation worker marker is emitted. Import-based class filtering would
not establish safety: a worker could reach other installed methods by ordinary
Objective-C lookup. CoreFoundation and other mapped providers still require
their own independent proofs.
