# Darwin main-queue and dispatch_once client

Run `dispatch-main.macho` without arguments. It must exit 0 from the nested
callback, write nothing to stderr, and print these four lines to stdout:

```text
submitted
first
second
nested
```

`main` calls the same non-inlined helper twice. Each call enqueues a stack
block capturing its own integer; neither may run before the helper returns.
The first callback appends a third, noncapturing block to the main queue.
Status 11 means a captured index did not match its turn; status 12 means the
nested block ran before the first two callbacks finished. A timeout also fails:
`dispatch_main()` does not return.

For a relaunch check, run `dispatch-main.macho leave` first. It prints only
`pending` and returns 0 without draining its pending stack block. That block
would exit 11 if invoked. The next no-argument launch must still produce the
four lines above and exit 0. Every output line ends in LF.

## Foundation main operations

`operations.macho` links plain Foundation, libobjc and libSystem. `mainQueue`
returns the same object across calls. A pair of stack blocks captures different
values. A direct dispatch between them must run second, and the operation
submitted by the first block must run last. Only then does the client print
`main operations: PASS` and exit 0.

`leave` exits before dispatch starts. The next launch must not inherit that
work. On Space, `private` must exit 127 when it tries to create another queue.
Run the same sequence with plain Foundation and with XML Foundation plus
the XML2 parser. Both provide the class and share the libSystem FIFO.

## Private serial queues

`serial.macho` checks that `dispatch_once_f` forwards the original context
once, that two queues have distinct identities, and that nested synchronous
work finishes before each caller returns. It releases both queues. The
Space-only `recursive` case exits 127 on synchronous self-submission. Do not
run that case on macOS, where it can deadlock.

## Once callbacks

On macOS (Intel or Rosetta), run `./dispatch-main.macho once` twice. Each
launch must print `dispatch_once: PASS` followed by LF, write nothing to
stderr and exit 0. The outer block captures an integer, then initializes a
second predicate while the first is still active. Both blocks must run
synchronously, in order. After both return, the client checks both tokens,
repeats the outer call through the SDK wrapper, and calls the exported
function directly on the completed inner token. Neither repeat may invoke
its block.

On Space, run `darwinrun queue once`, `darwinrun queue recurse`, then
`darwinrun queue once` with this Mach-O packaged as the executable. The two
`once` runs must match macOS. `recurse` is Space-only: waiting for the outer
call would deadlock the single guest thread, so the provider must terminate
that launch with exit 127 and no guest output. Running the inner callback
instead exits 16; returning from the outer call exits 17. Do not run
`recurse` on macOS.

The [10.12 SDK header](https://github.com/phracker/MacOSX-SDKs/blob/041600eda65c6a668f66cb7d56b7d1da3e8bcc93/MacOSX10.12.sdk/usr/include/dispatch/once.h)
defines `dispatch_once_t` as `long` and skips the call when the predicate is
`~0L`. The signed Spectacle 1.2 **executable**, not its Sparkle framework,
imports `_dispatch_once` from libSystem. For example, at `0x10000aefe` it
compares the predicate with `-1` and calls `_dispatch_once` at `0x10000af26`
only if they differ. The framework's `_dispatch_get_global_queue` import is
separate and is not provided by this change.

## Reproduce

From the Space root, using Debian Clang/LLD 19.1.7 and the
[macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check):

```bash
work=.amp/in/orb-backup/apple-cli
for run in one two; do
  bash fixtures/darwin-dispatch-main/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/dispatch-main-rebuild/$run" || exit 1
done
```

Both builds matched the 13,952-byte x86_64 Mach-O byte for byte (SHA-256
`d34d40c4158bf0713463e98ffb3bce4b59b3257e31892a0078b4f0da4e87eae0`).
It links only libSystem: the SDK inlines `dispatch_get_main_queue()` as the
address of `__dispatch_main_q`; `dispatch_once`, `dispatch_async`,
`dispatch_main`, and C `exit` are function imports.
