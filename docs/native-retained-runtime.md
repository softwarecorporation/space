# Retained native SCI ownership

Retained mode2 now owns its private component/capability record, clone page-table
tree, image frames,512-frame application heap, ring/pixel frames, metadata and
allocator ledger. Mode1 owns the same resources and releases them when its entry
returns. Whole-image copying preserves compiled mutable globals per activation;
import patches target the owned image frames, including patches across a page
boundary. Shared library providers retain their explicit shared lifetime.

The old actual same-image test returned1 then2 across two fresh activations at
`/tmp/space-global-state-baseline-2/`. A separate heap did not establish fresh
initialized data. The new counter fixture is compiled from ordinary source and
checks independent initialized globals on initial and resumed entries.

`runtime-retained.in` maintains a bounded64-record catalog. An opaque positive
handle contains a slot and monotonic generation, never a metadata pointer or raw
capability index. Every operation checks that generation against the live ledger,
component ID, exact component/capability ownership and domain. Generation wrap
refuses admission. Only kernel-owned callers may use these helpers; the whole
`runtime-instance-` prefix is absent from the flat SCI registry.

The supervisor captures `runtime-instance-last-handle` immediately after load.
`sci-sync-handle` travels with the existing retained record and proof snapshots.
`runtime-instance-resume(handle,entry,argument)` requires the original entry and
owned cap-info address, establishes that instance's allocator/context and invokes
the abort-aware runtime boundary. An emitted abort marks the instance retiring.
`runtime-instance-retire(handle)` prevents further resume; repeated retirement of
the same still-owned generation succeeds. After withdrawing routes, draining the
ring and detaching owned surfaces, the supervisor calls
`runtime-instance-release(handle)`. Stale release/retire/resume fail after reuse.

`runtime-instance-can-admit(count)` checks reusable catalog, domain and private
capability capacity. Global capability allocation remains monotonic; only the
private never-escaped runtime slots are recycled. These handles do not turn
trusted CPL0 SCI execution into hardware protection.

Kernel ring/pixel aliases and the temporary root-realm component edge are
restored immediately after initial activation, before handle publication. Their
saved locations are cleared, so later close cannot restore a freed predecessor
when instances retire in a different order. Supervisors use physical owned
ring/pixel addresses; guests use their clone mappings. General retained serial
syscall translation and asynchronous volume lifetimes remain separate contracts.
Retained clients publish no free-form exports; future retained service providers
need explicit owned export leases before they can participate in that registry.

The QEMU `qemu64` check requires 70 cycles. Each cycle includes nine initial
entries (eight normal returns and one abort) and 23 resumed entries
(21 normal returns and two aborts). Rejected calls do not enter the guest.

The quota fixture keeps four allocations live across four resumes. Each
524,264-byte payload costs 512 KiB with the 8-byte size and 16-byte channel
headers. The fourth fits exactly in 2 MiB. The fifth identical request must
fail and trigger abort 134. The kernel checks that the handle refuses another
resume and releases it without an explicit retire. It then loads the same
image with a fresh generation. On one resume the guest allocates three words
(7, 11, 24) and returns 42. On the next it calls the `sum` app's CRC-32 routine on the
same 24 bytes through a saved pointer. The expected result is 1734147188.
Only then does the kernel print `retained-contract: cumulative quota recovered 4`.
Each cycle also checks single-request oversize aborts on initial entry and
after that read, and compares both original boot images byte for byte. It
checks independent globals of simultaneous copies of the same image, interleaved close/reuse, continued peer execution,
stale-generation refusal and stable frame/heap/domain/capability/object/export
state after warmup. Run `scripts/check-native-retained.py --in /path/to/in --out
/new/output` to repeat it. GUI close/fence integration and its actual product
session stress are a further gate, owned by the GUI supervisor.

Three more instances exercise normal release. Two each keep a small buffer
and three 512 KiB charges alive across resumes. A fourth charge fails until
the guest frees one block. The guest grows the small buffer, checks that a
failed resize preserved it, spends the released quota once and verifies the
same CRC. One instance frees the buffer with `realloc(p, 0)`. The other keeps
it until release while a third instance allocates a different buffer. After
that release the third instance grows and shrinks its own buffer, checking
the surviving words each time. Retired handles cannot resume the new owners.

These instances run first so the free list has held both copies of the larger
image before the initial abort test. The abort must leave the free-frame count
and heap high-water mark unchanged, even in the first cycle.

The checker requires one allocator reuse line followed by one quota recovery
before each numbered cycle, then the final PASS, shell greeting and a reply to `halt`.
It rejects missing, duplicate and out-of-order events even under `python3 -O`.
In `report.json`, `cycles`, `cumulative_quota_recoveries` and
`allocator_release_reuses` count serial events. `derived_from_cycles` lists
the totals computed from the fixture. `heap_reads_after_resume` counts the
eight activations per cycle that read data kept from an earlier activation,
not individual memory loads.

The host has 300 seconds to start QEMU before the 90-second guest deadline
begins. On a slow host, set `QEMU_STARTUP_TIMEOUT` to the number of seconds
to wait for QEMU's pidfile. This does not extend the guest deadline or the
20 seconds allowed for the shell to acknowledge `halt`.

## Compare the guest with Rust

`--rust-zlib` runs a [Cargo oracle](../fixtures/runtime-failure/zlib/src/main.rs)
that compresses six copies of `Space!` and checks its own round trip. Only
the host enables `miniz_oxide`'s `with-alloc` feature, which deflate requires.
The harness embeds the stream and checks every byte echoed by the
[guest](../fixtures/runtime-failure/zlib/reference.in) against the oracle.
The [no_std verifier](../fixtures/runtime-failure/zlib/src/lib.rs) checks the
zlib method, window size, dictionary flag and header check bits. It inflates
the raw payload with `miniz_oxide` 0.8.9 into a fixed buffer and requires
three results together: the final block completed, the inflater consumed
every byte of the payload and it wrote exactly 36 bytes. It compares those
bytes with the original and checks `adler2` 2.0.1 against the big-endian
trailer. The guest must reject separate one-bit changes to the header and
trailer, and one extra zero byte inserted before the trailer, before
reporting Adler-32 `3876719695`. Without the consumption requirement the
inflater stops at the final block and accepts the unread byte. The host
tests check the original stream and three variants with extra bytes before
the trailer. Run them with
`cargo test --locked --manifest-path fixtures/runtime-failure/zlib/Cargo.toml`.

The `--rust-checksum` check links `crc32fast` 1.5.0 into the test
kernel with Cargo's default features disabled. Before the first cycle the
kernel runs the [same reference](../fixtures/runtime-failure/checksum/reference.in)
as the host. It checks the `sum` app's `.in` routine against Rust on each
prefix from 0 through 24 bytes. The serial log must contain
`retained-contract: crc32fast 1734147188` and cycles 1 through 70 in order.
The recovered allocator computes the 24-byte CRC from its private heap.

`--rust-inflate` links `miniz_oxide` 0.8.9 with default features disabled.
The [guest](../fixtures/runtime-failure/inflate/reference.in) passes an
11-byte raw DEFLATE stream to a [no_std adapter](../fixtures/runtime-failure/inflate/src/lib.rs).
It inflates into a 36-byte stack buffer and compares every byte with six
copies of `Space!`. The [Cargo oracle](../fixtures/runtime-failure/inflate/src/main.rs)
feeds the stream in five-byte chunks and returns the decoded bytes to the
checker. Both require `TINFLStatus::Failed` when the block type changes to
the reserved value 3. The guest reports the byte count only after both checks.

`--rust-adler` links `adler2` 2.0.1 without default features. Its
`adler32_slice` takes a byte slice and returns a `u32`, so the
[guest](../fixtures/runtime-failure/adler/reference.in) uses the same
Inauguration buffer binding without an OS adapter. A separate
[Cargo oracle](../fixtures/runtime-failure/adler/src/main.rs) encodes 7, 11
and 24 as little-endian 64-bit words. The first retained event must match
the oracle (`retained-contract: adler2 36700203`). The 70 cycles still check
CRC-32. `report.json` records both Adler values and hashes of the fixture
sources and manifests alongside the compiler, kernel and packed image hashes.

`--rust-murmur` runs `hash32` 0.3.1's non-cryptographic Murmur3 hasher.
The [no_std adapter](../fixtures/runtime-failure/murmur/src/lib.rs) passes
the guest's 24 bytes to `Murmur3Hasher` in one write. The independent
[Cargo oracle](../fixtures/runtime-failure/murmur/src/main.rs) writes the
same three little-endian words separately. The first event must match the
full 32-bit result (`retained-contract: hash32 24193024`). Changing only
the guest's last word from 24 to 25 produced 1308068509 and the checker
rejected event 1. The retained cycles still check CRC-32.

Native CI compares `counter.sci` and `allocation.sci` byte for byte against
the plain build in each Rust mode. Only the test kernel links Rust. The
plain check still needs no Cargo.

Use an Inauguration compiler that supports `bytes-u32` buffer bindings and
`build.default-features`. The guest build needs the `x86_64-unknown-none`
Rust target, GNU `ld` with `elf_x86_64` support and GNU `objcopy` on `PATH`.
Use an empty output directory for each run.

```sh
rustup target add x86_64-unknown-none
"$IN" build --path fixtures/runtime-failure/checksum --out /tmp/checksum
/tmp/checksum
python3 scripts/check-native-retained.py --in "$IN" --out /tmp/retained-plain
python3 scripts/check-native-retained.py --in "$IN" --rust-zlib --out /tmp/retained-zlib
python3 scripts/check-native-retained.py --in "$IN" --rust-checksum --out /tmp/retained-rust
python3 scripts/check-native-retained.py --in "$IN" --rust-inflate --out /tmp/retained-inflate
python3 scripts/check-native-retained.py --in "$IN" --rust-adler --out /tmp/retained-adler
python3 scripts/check-native-retained.py --in "$IN" --rust-murmur --out /tmp/retained-murmur
```

On `qemu64` the plain build and all five Rust modes must emit byte-identical SCI payloads.
As a negative control, passing only 16 bytes to Rust for the 17-byte prefix
made the host exit 19 and the kernel report −19 and halt before cycle 1.
