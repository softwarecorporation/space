# Foundation dispatch workers and shared readers

## QEMU: the plain Foundation worker

[bundle-worker.m](bundle-worker.m) submits a Block capturing the local
`[NSBundle mainBundle]` to the global dispatch queue. The worker checks that
its `currentThread` differs from `mainThread`, reads the captured bundle's
`executablePath`, and posts that path as a notification name. Main posts it
too. Both callers must enter their synchronous callbacks before either can
return. The worker prints the path delivered in its callback, not the argument.
The gate requires this transcript on each of two launches of the same image:

```text
space> darwinrun probe /bundle-worker.macho
/bundle-worker.macho
Foundation worker and main met in notification callbacks
darwin: process exit 0
```

`FWP1` admits **only** the mapped graph of worker-capable libSystem (21),
ordinary plain Foundation (23, `FEX3` or legacy `FEX2` with `FWP1`), and counted libobjc
(24, feature bits `0x7fff` and observer ABI `OWR1`). Record 20 is the SDK
client. The packager also generates executable-path metadata (25).
The client has no CoreFoundation load command or bind. Clearing `FWP1`,
clearing `OWR1`, or adding CoreFoundation (29) without importing it each
refuses the same executable before entry. `FWP1` does not admit XML images.

`unused-iokit.macho` links the same client with a required IOKit load command
before its used ordinals. It passes with the three-function `IOQ1` provider:
the loader validates record 35 but neither maps it nor widens the worker graph.
Removing the record fails dependency loading; removing its revision tag leaves
the page mapped and worker admission refuses the resulting graph.

## QEMU: the XML Foundation worker

[xml-worker.m](xml-worker.m) uses `+[NSString stringWithUTF8String:]` and
`-[NSXMLDocument initWithXMLString:options:error:]`; no files or URLs are
involved. The global dispatch Block checks that it is not on `mainThread`.
Main and the worker start together and hold their two parsed documents live
before querying them. Each requires exactly one XPath result and checks the
returned node's name (`main` or `worker`), not just the array count.
The worker also requires malformed XML to return nil with an `NSError` that
has a nonempty domain. In `--space` mode main requires the same result for
an explicit ISO-8859-1 declaration: the Space string initializer accepts
declaration-free UTF-8 text. All inputs are below 4 KiB.

With Expat configured, the gate expects this transcript twice:

```text
space> darwinrun xml --space
XML worker and main selected distinct elements; malformed input returned NSError
darwin: process exit 0
```

This graph uses libSystem (21), XML Foundation (23, `XFD2` and `FXW1`),
counted libobjc (24) and the XML parser (43, `XML2` and `XMW1`).
The SDK client imports `NSString`, `NSThread` and `NSXMLDocument` from
Foundation, dispatch from libSystem, and no CoreFoundation symbols. Removing
either worker marker or adding unimported **unmarked** CoreFoundation must refuse before
entry (`darwin: unresolved symbol or unsupported fixup`). Omitting record 43
instead fails provider loading (`darwin: missing or invalid Foundation XML
parser`). None of the refused runs should print a client or process exit line.

### XML, zlib and CommonCrypto in one worker client

`xml-checksums-worker.macho` builds the same [XML client](xml-worker.m) with
`XML_CHECKSUMS`. Main and the dispatch worker each hash the UTF-8 name
returned by their own XPath query, without its NUL terminator. A rendezvous
after the first byte ensures both documents, checksum accumulators and
stack-local SHA-1 contexts are live before either computation finishes.

| Node name | CRC32 | Adler32 | SHA-1 |
| --- | --- | --- | --- |
| `main` | `bf28cd64` | `041b01a6` | `b28b7af69320201d1cf206ebf28373980add1451` |
| `worker` | `9fb2bf62` | `0940029b` | `10f5ebe6acb4467b71602be4c4fdb44c44fa26b6` |

The SDK binds `_crc32` and `_adler32` to libz.1, and `_CC_SHA1_Init`,
`_CC_SHA1_Update` and `_CC_SHA1_Final` to libSystem, not a separate dylib.
On success the client prints the line below and returns 0. Use `--space`
to require the main-thread encoding refusal as well as the worker's malformed
XML check. Run with a timeout: an inline or unserviced queue cannot pass.

```text
XML worker and main: XPath + CRC32 + Adler32 + SHA-1: PASS
```

### XML, AXValue and CoreGraphics geometry in one worker client

`xml-ax-worker.macho` builds [xml-worker.m](xml-worker.m) with `XML_AX` and
the macOS 10.12 SDK's ApplicationServices umbrella header. Each lane sets a
rectangle's width from its selected node's name length and boxes it with
`AXValueCreate`. Neither lane reads until both immutable values exist. Each
then takes ownership of the other lane's Create reference, checks its nonzero
AX type ID with `CFGetTypeID`, unboxes it with `AXValueGetValue`, and checks
all four components before releasing it with `CFRelease`.

| XPath result | Boxed `(x, y, width, height)` | Expected `CGRectIntersection` with `(0, 0, 9, 12)` |
| --- | --- | --- |
| `main` (read by worker) | `(-2, 5, 4, 11)` | `(0, 5, 2, 7)` |
| `worker` (read by main) | `(5, -3, 6, 9)` | `(5, 0, 4, 6)` |

With `--space`, both lanes require `AXIsProcessTrustedWithOptions(NULL)` to
return false; without that flag, the client makes no assertion about a host's
accessibility permissions. The XML identity, XPath and malformed-input checks
still apply. Expected stdout on success (exit 0):

```text
XML worker and main: XPath + AXValue + CGRectIntersection: PASS
```

The five load commands are libobjc, CoreFoundation, Foundation, libSystem
and ApplicationServices, in that order. CoreFoundation supplies `CFGetTypeID`
and `CFRelease`; ApplicationServices supplies `AXValueCreate`, `AXValueGetTypeID`,
`AXValueGetValue`, `AXIsProcessTrustedWithOptions` and the re-exported
`CGRectIntersection`. Linking with `-no_implicit_dylibs` keeps CoreGraphics
out of the client's load commands and ordinals. This is a build-time import
check; worker admission and execution require the separate Space boot gate.

### XML, FSRefs and private Carbon events

`xml-event-file-worker.macho <directory> <file>` takes two absolute paths.
Main resolves the directory; the dispatch worker resolves the file. For
example, with `Data` selected in a packaged `Reader.app`, pass `/Applications`
and `/Applications/Reader.app/Contents/Resources/Data`. The XML documents are
still in memory; the fixture checks file kind, not contents.

Each lane requires `FSPathMakeRef` and `FSGetCatalogInfo(kFSCatInfoNodeFlags)`
to agree on the expected kind. It copies that kind (`D` or `F`) and its XPath
result (`main` or `worker`) into an eight-byte `XRes` parameter on its own
`XFil` event. After both lanes report readiness, each reads the other's event,
checks the parameter type, size and bytes, and releases the event. Neither
event enters a queue; the client registers no hotkeys. A failed lookup also
reaches the rendezvous, so a missing worker file cannot strand main there.

On success main prints this line and exits 0:

```text
XML worker and main: XPath + FSRef + Carbon event parameters: PASS
```

| Exit | Meaning |
| --- | --- |
| 1–7 | Thread identity (1), XML string creation (2), parse (3), XPath count (4), node name (5), malformed-input NSError (6), stdout (7). |
| 8–10 | Path lookup failed (8), catalog lookup failed (9), or the two APIs disagree or report the wrong kind (10). |
| 11 | `FSPathMakeRef` returned `fnfErr` for the worker file. Test with a valid directory and an absent or unselected sibling of `Data`; expect no success line. |
| 12–14 | `CreateEvent` failed (12), setting the parameter failed (13), or reading or validating the peer parameter failed (14). |
| 64 | Wrong argument count. This variant does not take `--space`. |

The SDK executable imports `FSPathMakeRef` and `FSGetCatalogInfo` from
CoreServices (ordinal 4), and `CreateEvent`, `SetEventParameter`,
`GetEventParameter` and `ReleaseEvent` from Carbon (ordinal 5). The only other
load commands for libraries are libobjc, Foundation and libSystem, in that
order. `rebuild.sh` checks the actual load commands and dyld binds.

## Other SDK clients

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
* **Dictionary worker:** requests the global dispatch queue, checks `currentThread` vs.
  `mainThread`, and rendezvous occurs *inside* both equality callbacks. Its SDK
  ordinal for `NSDictionary` requires CoreFoundation. With `CFW1`, `PRV1` and
  XML Foundation it prints `Foundation concurrent readers: PASS`. The same
  client remains refused before entry with plain Foundation.
* **Observer retirement:** [retire.m](retire.m) unregisters itself during a
  selector callback, drops the last client reference, and posts again. The
  nested post must not deliver; `dealloc` must run exactly once, after the
  callback returns; the retained notification still has its original name.
  In QEMU `darwinrun retire` exited 3 (premature deallocation) on the earlier
  plain and XML images. Both new images print `Foundation observer retirement:
  PASS` and exit 0 on repeated launches.
* **Finalization:** [weak-observer.m](weak-observer.m) registers 32 successive
  counted observers without removing them. Each posts from `-dealloc`. The
  previous pair of providers delivered into the disposing object (exit 3).
  With new Foundation and old counted libobjc, registration refuses (127).
  With both new providers, `darwinrun weak` prints `Foundation zeroing
  observer: PASS` and exits 0. `mutate` and `swap` try to change a subscribed
  object's ownership protocol; each must print `Foundation: changing observed
  retain` and exit 127. `custom` installs the override first; registration
  then prints no callback and refuses after `Foundation: registering custom
  ownership` (127). The same ownership-method edit succeeds after disposal.
* **Actual dispatch worker, no Foundation:** [weak-runtime.m](weak-runtime.m)
  exercises the private `OWR1` hook from an SDK client with **only** records
  20, 21 and 24. The worker loads the observer retained. Main drops its last
  reference. While the worker is inside `-dealloc`, and again after it
  returns, main can no longer load the observer. `darwinrun weak` prints
  `Counted observer main/worker handoff: PASS` and exits 0. This Space-only
  ABI probe is not an application API or a Foundation worker test.

`bash rebuild.sh /path/to/MacOSX10.12.sdk output-dir` verifies the fixture Mach-Os
byte for byte with Clang/LLD 19. It checks the bundle and XML workers' load
commands and the library ordinals of the checksum, AX, CF, geometry, Carbon and FSRef functions.
The dictionary and observer clients use CoreFoundation (29) in addition to
libSystem, Foundation and libobjc. The XML variant uses `foundation-xml.bin`
for record 23 with `43:xml.bin`.

## Host provider checks (not Space worker admission)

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
can destroy the target or info underneath the first fire. Two owners of a
mutable request first exchange a reference while the writer is inside the
header value's `copyWithZone:`. Before the ownership fix, the non-final
release trapped. Both owners then make independent copies and rendezvous
inside 128 case-insensitive header lookups each. They repeat the reads on an
immutable copy. Neither retain nor a non-final release accesses header data;
final release still requires exclusive access.

Two focused cases can also run individually (`check-readers image.bin fd` or
`task`). The first stops a real pipe write after its descriptor is captured,
closes twice, and lets `dup` choose a free descriptor. Previously the new pipe
received all nine bytes. Now the original pipe receives all nine, the new
reader gets `EAGAIN`, and the original descriptor is closed after the write.
The second replaces a task's path between the other context's getter and
its use of that value. Previously its last ownership count reached zero;
now one lease remains until that context fetches the replacement, and task
teardown releases the remaining value. Neither test executes a subprocess.

For XML run the driver with both the old `XML2` and the new `XML2` bearing
`XMW1` at offset 4084. Two 64 KiB pthread stacks parse valid and malformed
files simultaneously. Legacy XML2 uses a caller-side lock at GCD2 offset
`0x103` (absent in single-context libSystem). XMW1 protects the heap in the
parser entry itself; the test leaves `0x103` locked throughout that run to
catch accidental use. Neither the v2 symbol nor the tree ABI changes. The
driver then forces two cold queries against the *same* document to allocate
their text before either can publish. Both see the same two elements, both
losing allocations are freed, and an attribute survives document release.

## Provider state and concurrency limits

| State | Status |
| --- | --- |
| `NSThread` identity and dictionaries | Already context-specific. `___error` identifies main or worker. Main and worker slots publish complete candidates, dropping the loser outside the arena lock. [Separate provider check](../darwin-thread/README.md#gcd2-worker-identity) covers worker-first initialization. The two stacks are distinct; the worker identity slot is in the queue page, not on its stack. |
| Owned arrays, enumerators, dictionaries, `NSError`, `NSXMLDocument` | Retain/release atomically claim final teardown. Dictionary readers and array snapshots can overlap, including from guest callbacks. A conflicting writer is refused. Callers synchronize ordinary mutable collection access and keep receivers alive for the call. |
| Notification centers and notifications | Registration does **not** retain the observer. `OWR1` registers a counted-root subscription, claims a strong reference for delivery, and clears the target before guest `-dealloc`. Removal and snapshots own the record, not the target. Notice slots cannot be reused while retained. Custom ownership cannot be substituted for root counts. Without `OWR1`, an older counted libobjc refuses registration; the pre-count single-context ABI still requires explicit removal. |
| XML documents | A cold query copies the selected fields. Under the shared object-arena reservation lock it publishes exactly one complete set of private immutable node, attribute and string views. A losing query consumes no arena space and frees its text buffer. Published wrappers and text live until launch reset, not document release. Query arguments and result-array methods still dispatch outside that lock. |
| Timer and request | An active fire pins the timer, target and info across IMP lookup and the action. Invalidation prevents future fires immediately; the last active fire releases detached children after unlocking. The `userInfo` result outside a fire is borrowed; callers must coordinate invalidation while using it. Mutable request header reads and copies can overlap; a conflicting header write refuses the activation. The lookup returns a borrowed value. Callers must coordinate subsequent mutation while using it. |
| File handles and pipes | A write claims the fd after the data object's callbacks. A close that wins before that claim refuses the write; one that follows it removes the public fd and defers physical close until the last writer finishes. No handle lock spans a syscall or guest IMP. A number obtained by `fileDescriptor` is **not** a lease: external fd users must still coordinate close. Retained pipe endpoints survive release of their pipe. |
| `NSTask` | Its 13 installed methods cover init, five get/set pairs, retain and release. Copy/retain runs before publication; release runs after unlocking. Each context can borrow one value per property until its next get/set for that property or task teardown. `-launch` is not installed: no argument snapshot, child execution or launch-time safety is claimed. |

### Remaining method-table audit

The following audit covers installed methods, not a count of concurrent tests.
XML adds method lists for private attribute and error classes; its host tests
do not establish guest worker admission. In addition to the families above:

| Family | What the installed implementations do, and what remains |
| --- | --- |
| `NSArray`, `NSMutableArray`, owned arrays and enumerators | Copying Space's concrete mutable array reserves its slots through each element's retain. The [SDK client](../darwin-mutable-array/) checks reentrant read and removal in QEMU. `check-readers image.bin cursor` races individual and three-item reads on the same immutable snapshot: all 16 items must appear exactly once across both contexts. The earlier cursor repeated an item. Enumeration state and batch output remain caller-owned. Subclass-provided accessors are application code. |
| `NSAssertionHandler` | `currentHandler` reads the executing thread's dictionary at `NSAssertionHandlerKey`, installing a default only when absent. The [SDK guest and two-context provider check](../darwin-assertion-handler/) verify custom failure dispatch, replacement, removal and independent defaults in plain and XML Foundation. The default failure selectors still write a diagnostic and terminate; this is not exception unwinding or Space worker admission. |
| `NSMethodSignature`, `NSInvocation` | `invoke` checks the signature and sends the message using one snapshot of the target, selector and BOOL arguments. `check-readers image.bin invoke` replaces all three during type lookup; the first message must use the old values and the next the replacements. Individual setters do not form a transaction. The caller must keep the unretained targets alive through each send; the provider does not implement `retainArguments`. |
| `NSCharacterSet`, `NSMutableCharacterSet` | Built-in sets are read-only. Union snapshots its argument before locking the destination, then publishes all changes together. Membership, trimming and inversion read one consistent set. `check-readers image.bin sets` races disjoint unions on fresh mutable whitespace sets: the space and all 64 additions survive, and the next scalar stays absent. |
| `NSFormatter`, `NSByteCountFormatter` | Formatter itself adds no methods. Byte-count formatting samples one padding byte, then uses local output; shared formatter mutation lacks a concurrency test. |
| `NSError`, `NSException` | Construct before publication. Errors copy their domain/dictionary; immutable reads depend on the latter and atomic object lifetime. Exceptions copy/retain children but use no-op retain/release on the launch-lifetime instance; `raise` formats then terminates. This is not general cross-thread exception propagation. |
| `NSString`, `NSBundle`, `NSProcessInfo`, `NSFileManager`, `NSURLDownload` | String bytes and bundle/process/manager singleton data are immutable after publication. Path and string creation allocate; access delegates to libSystem. Download queries read a MIME string; both transfer initializers refuse. None proves worker safety of arbitrary guest string callbacks or another provider. |
| C exports and XML private classes | `NSInsetRect` operates on caller storage. Logging formats into a per-call stack buffer; search and temp paths query the namespace; class/selector conversion uses the launch-slot interner. XML attribute/node accessors only read published views, XML errors are static, and generic XML node init refuses. |

`OWR1` uses a tag at libobjc header offset `0xfd0` and a private entry at
`0xfd4`. The 24 target records occupy the tail of the existing count page,
after both autorelease-pool stacks. Losing the last owner, a retained load,
and editing an observed ownership method are coordinated without running an
IMP under the runtime writer lock. This is not general ARC weak-ivar support;
`OWR1` alone does not admit a worker. The callback tests exercise normal
returns; they do not establish cleanup after nonlocal exit from an IMP.

The plain image's `FWP1` and the XML image's `FXW1` apply to their respective
complete graphs above, not a list of
imported classes: a worker can reach other installed methods by ordinary
Objective-C lookup. The notification rendezvous does not prove arbitrary
guest callbacks safe. CoreFoundation needs its own `CFW1`/`PRV1` checks;
AppKit remains outside the tested graph.
