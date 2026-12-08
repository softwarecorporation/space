# Darwin main-queue dispatch client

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

## Reproduce

From the Space root, using Debian Clang/LLD 19.1.7 and the
[macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check):

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-dispatch-main/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/dispatch-main-rebuild"
```

The script compares the rebuilt x86_64 Mach-O against the included binary.
It links only libSystem: the SDK inlines `dispatch_get_main_queue()` as the
address of `__dispatch_main_q`; `dispatch_async`, `dispatch_main`, and C
`exit` are function imports (`_dispatch_async`, `_dispatch_main`, `_exit`).
