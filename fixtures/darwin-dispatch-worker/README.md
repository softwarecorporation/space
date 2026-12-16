# Darwin global queues: independent worker progress and priority

Spectacle 1.2's Sparkle framework requests `_dispatch_get_global_queue` at
lookup 154. This separate SDK client is the positive acceptance test. A bind
or a non-null queue alone is not a pass. Do not add this import to the working
[main-queue fixture](../darwin-dispatch-main/).

## Run the same Mach-O

- **macOS (Intel or Rosetta):** `python3 fixtures/darwin-dispatch-worker/check-output.py`.
  The host kills the process after ten seconds. Success requires exit 0,
  empty stderr and exactly [expected.txt](expected.txt) on stdout, including LF.
- **Space/QEMU:** package `20:fixtures/darwin-dispatch-worker/dispatch-worker.macho`
  and `21:<built libsystem.bin>` with `scripts/pack-sci-image.py` and the
  source-built kernel. Run `python3 fixtures/darwin-dispatch-worker/check-qemu.py "$image"`
  with the resulting packed image. In a single boot the runner requires this
  exact sequence, with a 40-second host deadline for each prompt:

  ```text
  space> darwinrun worker space fault
  dispatch worker: faulting
  darwin: process exit -1
  space> darwinrun worker space
  dispatch worker -> main: PASS
  darwin: process exit 0
  space> darwinrun worker space
  dispatch worker -> main: PASS
  darwin: process exit 0
  space> darwinrun worker space priority
  dispatch priority: H1 H2 D1 D2
  darwin: process exit 0
  space>
  ```

  `space fault` prints its marker from the worker after the context checks,
  then executes `ud2` while main is waiting for its result. The fault must end
  the activation, not just the callback. Both subsequent launches must pass
  with fresh state, without restarting QEMU. Do not run `space fault` on macOS.

  The `space` argument checks the execution stacks as well as the queue order:
  the worker must run off the entry stack, and both main callbacks must run on
  it. This check compares the [top 64 KiB of each stack](../../components/darwin/darwin-linked.in),
  not an added pthread import. Do not use that mode on macOS: `dispatch_main`
  can park the initial thread; the portable check tests main-queue ordering,
  not the stack on which native libdispatch implements it.

## Pending work priority (Space only)

`space priority` requires stable, distinct default (0) and high (2) handles,
neither null nor the main queue (exit 19). Low (-2) and flags 1 on either
supported priority must return null (exit 20). Native macOS supports more
priorities and concurrent execution, so the no-argument test skips this mode.

A default block signals that it occupies Space's sole worker and waits at
an atomic gate. Main queues D1, H1, D2, H2 before opening the gate. Each block
checks its captured rank against the completion count and must run on the
gate block's stack region (exit 21). Main prints only after all four pass.
This tests high before pending default and FIFO within each priority, not
interruption of an executing callback or OS thread scheduling priority.

## What distinguishes a worker

1. Main submits ticket `seed` to the default global queue (flags zero), then
   reuses the **same helper frame** to submit `seed + 1` to the main queue.
   Only after both `dispatch_async` calls return does it release the callbacks.
   The worker reads its block capture after acquiring that release. Borrowing
   the original block storage gives it the *main marker's* ticket instead.
2. Main polls an atomic integer with no calls, syscalls, sleeps or queue pump.
   The worker computes `3 * ticket`, enqueues a different capturing callback on
   main, then publishes the result. There is no deadline in guest code.
3. Main validates the result and enters `dispatch_main`. The original marker
   must run before the worker's completion block. Only the completion block
   can print the success line and exit 0.

An eager inline global callback cannot get past the acknowledgement: main
has not returned from submission. A global queue aliased to the deferred
main queue leaves main waiting for a result it would have to produce itself.
Both fail at the host deadline. Running the completion inline on the worker
fails the marker/result check (exit 13). Other failure exits are 11 (early or
wrong-owner main marker), 12 (wrong worker ticket/stack), 14 (wrong result),
and 2 (bad invocation). This test does not require a worker pool or two CPUs.

## Context retention

Main obtains its `errno` address before submission. After both submissions
return it sets x87 round-down, SSE round-up and `errno = ERANGE`, then releases
the worker. Each row below must complete before the next starts; C atomic
release/acquire operations order the observations, not a delay:

| Context | Required action |
| --- | --- |
| Worker | Set x87 up, SSE down and `EDOM`; signal main and wait. |
| Main | Verify down/up and `ERANGE`; change to toward-zero/nearest and `EINVAL`; release the worker. |
| Worker | Verify up/down and `EDOM`. Fault here if requested; otherwise restore the original FP controls, enqueue the completion and publish the result. |
| Main | Verify toward-zero/nearest and `EINVAL`; restore the original FP controls before entering `dispatch_main`. |

The client reads the x87 control word and the MXCSR control bits directly;
it does not compare floating-point exception status flags. Main performs no
calls or syscalls between releasing the worker and validating its result.
Space also checks both contexts initially have round-to-nearest and zero
`errno` (exit 15). Lost worker state exits 16; lost main state exits 17 or 18.
Native libdispatch need not provide the same startup values to a pooled worker.

In `space fault` and both `space` launches, the worker waits for main inside
a non-inlined helper with a volatile 320 KiB frame. The frame must lie in
the 512 KiB worker stack growing down from `0x61010000` (exit 22). The helper
writes a distinct byte every 4096 bytes and checks all 80 values after main
changes its `errno` (exit 24). Before and after the wait, a fresh `&errno`
lookup at depth must return the shallow worker's address, distinct from
main's, with `EDOM` intact (exit 23). The helper must return to the shallow
callback before it can trigger the requested fault or enqueue completion.
This exercises the downward extension, not the exact stack limit.

## Reproduce

Use Debian Clang/LLD 19.1.7 and the [pinned macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check).
From the Space root:

```bash
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
for run in one two; do
  bash fixtures/darwin-dispatch-worker/rebuild.sh "$sdk" ".amp/in/orb-backup/priority-sdk/$run" || exit 1
done
```

Each independent build checks that all eight global queue lookups survive
optimization, checks the import list and compares its output with the fixture.
Clang adds `___stack_chk_guard` and `___stack_chk_fail` for the large frame.
The QEMU CPU exposes RDRAND so the loader can initialize the guard.
The 17,992-byte Mach-O
links only libSystem; its SHA-256 is
`ac7679661adcae3552360aeef8c06f40145ff7890975c66abcf6e7bea907c293`.
