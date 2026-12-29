# Ephemeral native SCI activation lifecycle

The current native `runapp` path is trusted CPL0, despite its clone page tables.
A fresh-boot test is insufficient to certify its lifecycle: the retained baseline
at `/tmp/space-native-lifecycle-baseline/` exhausted the 64-slot capability table
after the standard application scenarios and 23 additional calculator/checksum
pairs. The next calculator activation was refused. The shell survived, but the
requested same-boot run could not complete.

Ordinary synchronous mode 1 activations are now ephemeral. Mode 0
remains asynchronous; an explicit kernel-only retained wrapper uses mode 2 for
GUI/SPDP/input instances. The retained wrapper is excluded from the flat SCI
symbol registry. Ephemeral instances publish no exports or resumable GUI state.

Each ephemeral instance owns a metadata/cap-info frame and a 512-entry heap
frame ledger. Its record tracks its clone tree, private component record and
capability slot, shared/pixel backing frames, prior kernel alias PTE values and
prior root-realm edge. Cleanup first revokes its authority and removes/restores
aliases, then releases its explicitly clone-owned private table tree and owned
backing frames. Boot images, library providers, persistent filesystem state and
asynchronous providers are outside that ledger. Retained mode2 clients now
carry their own equivalent ledger and exact-generation catalog handle.

Global capability allocation/revocation stays monotonic: arbitrary revoked raw
indices must never regain new authority. The runtime may recycle only its own
private ephemeral slots, never exposed by the supported application ABI, never
published as retained or delegated handles. Private component records obey the
same scope. Each record owns its 32-byte graph name so repeated publication
does not grow the kernel heap. The app receives grant bits and a domain identifier, while the
capability slot field remains zero. This is a trusted CPL0 lifecycle contract,
not opaque-handle hardware enforcement; CPL0 code can still inspect kernel
memory. General escaped capability reuse requires generation-bearing tokens.

The production loader now binds canonical `malloc`, `calloc`, `realloc` and
`free` imports to the activation's tracked allocator. Its reusable blocks are
separate from the raw application file-buffer heap. Explicit free, normal exit,
import refusal and scoped allocation abort all preserve ownership. Retained
mode2 clients use explicit retire/release after supervisor ring/surface fences;
asynchronous mode0 keeps its existing provider lifetime. Both mode1 and mode2
copy the complete initialized image before import binding, preserving mutable
globals per instance. Import patches affect only those owned frames. See the
[retained runtime contract](native-retained-runtime.md).

The production-loader check interleaves application activations with explicit
aborts after a live allocation and an over-quota request in one boot. It checks
stable free-frame count, heap high water, domain/capability counts, object arena,
clone ownership and export count after warmup. It also exercises actual allocator
ABI behavior, malformed private imports, refusal to recycle a generic revoked
capability, and refusal to destroy kernel or user trees through the clone API.
The QEMU run covered 81 scenarios including 70 calculator/checksum pairs.
It observed 151 normal activations and 136 quota aborts, and checked that
initialized globals start fresh on each load of the same image.

The registry reserves 4,096 slots in addition to the kernel exports. A repeat
registration of the same provider takes no extra slots, even when full. The
gate uses a second physical copy to test exact fit and refusal. Refusal leaves
library readiness and registration count unchanged. Supervisor runtime, foreign-process and
GUI-manager helpers are omitted from the flat registry; checked public
`gui-note-read` and `gui-note-write` remain available.

Run `scripts/check-native-lifecycle.py --in /path/to/in --out /new/output` to
repeat the real same-boot resource proof. The harness observes the production
loader after return; it does not replace its teardown implementation. These are
trusted CPL0 lifecycle tests, not protection against malicious native code.
