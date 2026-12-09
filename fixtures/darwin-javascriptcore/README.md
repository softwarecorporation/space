# JavaScriptCore evaluation and context lifetime

`javascriptcore.macho` is an x86_64 macOS command-line client compiled from
[plain C](javascriptcore.c) against the macOS 10.12 SDK. Run it with no
arguments or stdin. Success writes `JavaScriptCore: PASS` followed by LF to
stdout, writes nothing to stderr, and exits 0.

| Failure exit | Check |
| --- | --- |
| 1 | Create the initial global context with the default class. |
| 2 | Declare `total = 17`, define `advance(n)` to store `3 * total + n`, and call `advance(5)`: expect 56. |
| 3 | Evaluate a separate source string, `advance(9) / 4`: expect 44.25 (`total` is now 177). |
| 4 | `throw total - 200` must return NULL and set the exception out-parameter to the number −23. |
| 5 | After the exception, `advance(2)` must still succeed in the same context and yield 533. |
| 6 | Release that context and create another. |
| 7 | In the new context both `total` and `advance` must be undefined. The script yields 185 if both are absent, −1 otherwise. |
| 8 | `puts` failed. |

Each evaluation uses NULL for `this` and the source URL, starts at line 1, and
releases its script string. A successful evaluation requires a non-NULL result
and no exception. Both results and thrown values must satisfy `JSValueIsNumber`
*before* conversion. `JSValueToNumber` must complete without an exception and
produce the exact expected double, so a missing value, coercible string or NaN
does not count.

## Rebuild and inspect

Use Clang and LLD 19.1.7 and the [macOS 10.12 sparse SDK checkout](../darwin-cli/README.md#rebuild-and-check)
at `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```bash
work=.amp/in/orb-backup/apple-cli
git -C "$work/apple-sdks" sparse-checkout add \
  MacOSX10.12.sdk/System/Library/Frameworks/{CoreFoundation,JavaScriptCore}.framework
bash fixtures/darwin-javascriptcore/rebuild.sh \
  "$work/apple-sdks/MacOSX10.12.sdk" .amp/in/orb-backup/javascriptcore-client/rebuilt
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind fixtures/darwin-javascriptcore/javascriptcore.macho
```

The script compares the executable byte-for-byte with the fixture (13,088
bytes; SHA-256 `2081cddb2140e0e5b5770202f6b3cff522f192aed44d96b23acc58db1e87d3a3`).
It uses the SDK's public headers and link stubs only; no framework or Space
implementation is linked into the executable. The image names `/usr/lib/dyld`
and has these `LC_LOAD_DYLIB` commands in order:

| Ordinal | Install name | Bindings |
| --- | --- | --- |
| 1 | `/System/Library/Frameworks/JavaScriptCore.framework/Versions/A/JavaScriptCore` | `_JSGlobalContextCreate`, `_JSGlobalContextRelease`, `_JSStringCreateWithUTF8CString`, `_JSStringRelease`, `_JSEvaluateScript`, `_JSValueIsNumber`, `_JSValueToNumber` (all lazy) |
| 2 | `/usr/lib/libSystem.B.dylib` | `_puts` (lazy), `dyld_stub_binder` (ordinary) |

## Objective-C client

[javascriptcore-objc.m](javascriptcore-objc.m) is a separate MRC executable.
With no arguments or stdin its expected stdout is `JavaScriptCore ObjC: PASS`
followed by LF, with empty stderr and exit 0. It sends four `NSString` literals
to `evaluateScript:` on one `[JSContext new]` and releases that context before
returning. It checks every expected number with `isNumber` before `toDouble`:

| Failure exit | Check |
| --- | --- |
| 1 | `[JSContext new]` returned nil. |
| 2 | The first script starts `tally` at ten plus the length of a three-character string containing `é` and a literal NUL. `step(n)` updates `tally = 2 * tally + n`; `step(5)` must return 31. |
| 3 | A separate script evaluates `step(7) / 4`, setting `tally` to 69 and returning 17.25. |
| 4 | `throw tally - 90` must return a `JSValue` for `undefined` and leave the number −21 in `context.exception`. |
| 5 | Assigning nil to `context.exception` must clear it. |
| 6 | `step(4)` after the throw must return 142, with no exception. |
| 7 | `puts` failed. |

The [SDK's JSContext.h](https://github.com/phracker/MacOSX-SDKs/blob/041600eda65c6a668f66cb7d56b7d1da3e8bcc93/MacOSX10.12.sdk/System/Library/Frameworks/JavaScriptCore.framework/Versions/A/Headers/JSContext.h)
documents that the default `exceptionHandler` assigns uncaught exceptions to
`context.exception`. The client leaves the handler installed, reads the property
rather than treating the throw's return value as the exception, and clears it
explicitly. It does not assume a later successful evaluation clears an old
exception. No JS-to-native callback or Objective-C exception is involved.

Use the same compiler and SDK as above, with the [darwin-appkit sparse SDK
dependencies](../darwin-appkit/README.md#rebuild-and-inspect) for Foundation's
transitive headers, plus the JavaScriptCore framework:

```bash
bash fixtures/darwin-javascriptcore/rebuild-objc.sh \
  .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk \
  .amp/in/orb-backup/javascriptcore-client/objc-rebuilt
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind fixtures/darwin-javascriptcore/javascriptcore-objc.macho
```

The script compares the 13,256-byte executable byte-for-byte (SHA-256
`603ca7fefea28a3509fc7561e565a5e019ed49973c1648597778461476070888`).
Its load order and bindings differ from those of the C client:

| Ordinal | Dylib | Bindings |
| --- | --- | --- |
| 1 | CoreFoundation | `___CFConstantStringClassReference` (four ordinary binds in `__cfstring`) |
| 2 | JavaScriptCore | `_OBJC_CLASS_$_JSContext` (ordinary class reference) |
| 3 | libobjc | `_objc_msgSend` (ordinary GOT bind) |
| 4 | Foundation | Linked; no direct symbol bind |
| 5 | libSystem | `dyld_stub_binder` (ordinary GOT bind), `_puts` (lazy) |

`JSValue` is obtained from method results; the executable imports neither its
class symbol nor the JavaScriptCore C functions. Even `release` uses ordinary
message dispatch, with no ARC or autorelease-pool helpers. Inspecting these
bindings and rebuilding the Mach-O do not establish guest execution.

## Main-queue capture lifetime

[capture.m](capture.m) queues a Block with an Objective-C object capture, then
releases main's `JSContext` reference before any `JSValue` exists. Main seeds
the retained context with `11`. The callback runs two updates on that global
and checks their mean, `77.5`. A second callback creates a fresh context and
checks that neither the global nor the function survived. On Space this also
requires the first Block's disposal to return the single engine slot.

The same `capture.macho` on macOS and Space printed `main released; seed: 11`,
`callback: 77.5` and `fresh context: PASS`, then exited 0. The previous Space
provider exited 2 before the first line. `rebuild-capture.sh` takes the same
SDK and output-directory arguments as `rebuild-objc.sh` and compares all
14,016 bytes (SHA-256 `572c1a2770cb02c503ac9ad391f46effce82f85b76a7eb597ea22bbb55c1e65c`).
This client uses only the main queue; it does not request the global worker.

## Shared context on a dispatch worker

[worker.c](worker.c) creates one context on main and defines the JS globals
`total` and `bump`. Main evaluates `bump(3)` and a default global dispatch
worker evaluates `bump(7)`, each 224 times in that same context. At the start
of each 32-call batch, the worker signals readiness and main releases it with
C11 acquire/release atomics. The calls within a batch are not ordered. A
callback running inline on main sees the same thread-local `errno` address
and exits 3 before waiting. Each call must return its own numeric delta.

After acquiring the worker's completion signal, main checks that `total`
equals 2,240 and that `throw -total` returns NULL with numeric exception
−2,240. This uses 451 of the provider's 510 available result slots (setup,
448 increments, final read, throw). Only small integer results cross JS API
calls; the function and shared state stay reachable through JS globals. Main
releases the context, creates a fresh one, and checks that neither global
survived. With no arguments or stdin, success exits 0 with empty stderr and
exactly `JavaScriptCore worker: PASS` followed by LF on stdout.

Rebuild with the same SDK and toolchain as the C client:

```bash
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-javascriptcore/rebuild-worker.sh \
  "$work/apple-sdks/MacOSX10.12.sdk" "$work/jsc-worker-rebuilt"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind fixtures/darwin-javascriptcore/worker.macho
```

`rebuild-worker.sh` compares the output byte-for-byte with `worker.macho`
(13,512 bytes; SHA-256 `bedbf6d7c9d9193467478fde426c43fae9afa9e6d7a0106af16b502cae58fd40`).
This x86_64 PIE names `/usr/lib/dyld` and loads just two libraries:

| Ordinal | Install name | Bindings |
| --- | --- | --- |
| 1 | `/System/Library/Frameworks/JavaScriptCore.framework/Versions/A/JavaScriptCore` | Lazy: `_JSGlobalContextCreate`, `_JSGlobalContextRelease`, `_JSEvaluateScript`, `_JSStringCreateWithUTF8CString`, `_JSStringRelease`, `_JSValueIsNumber`, `_JSValueToNumber` |
| 2 | `/usr/lib/libSystem.B.dylib` | Lazy: `___error`, `_dispatch_async`, `_dispatch_get_global_queue`, `_exit`, `_puts`. Ordinary GOT: `__NSConcreteStackBlock`, `dyld_stub_binder` |

## Objective-C context shared with a worker, without Foundation

[objc-worker.m](objc-worker.m) calls the macOS 10.12 SDK `JSContext` and
`JSValue` interfaces. Its `SourceBytes` objects implement the two UTF-8 copy
messages the bridge requests; they are not `NSString` instances. The client
loads only JavaScriptCore, libobjc and libSystem. One source re-enters
`evaluateScript:` while the bridge is asking for its byte length.

The callback checks its thread-local `errno` address differs from main's.
Both threads update one JS global (starting at 1, then 16 increments of 3 and
16 of 7), while publishing, reading and clearing `context.exception`. The
worker then throws the total. Main retains the exception, sees the worker
clear it, releases the context, and still reads 161 from the retained value.
After releasing that last reference, a new context must see no old global.
Success prints `JavaScriptCore ObjC worker: PASS` and exits 0.

The worker throw invokes a copied stack Block after its installing frame has
returned. Main clears the handler while it is running. The invocation must
keep the captured `Witness` alive, re-enter evaluation on the worker, and
dispose of the capture on return. A second captured witness is released on
context teardown. The fresh context's default Block is callable and can be
reinstalled. `toDouble` on an object whose `valueOf` throws 53 must return NaN:
nil leaves the old exception alone, a custom handler observes 53 without
overwriting it, and the restored default stores 53. The client also calls a
borrowed handler after clearing the property and before its pool drains.

`rebuild-objc-worker.sh` takes the same SDK and output-directory arguments
as `rebuild-objc.sh` and verifies the exact dylib list and executable bytes
(20,168 bytes, SHA-256 `b54915a229f54c2dae389af61fab10af5af7ed443834e716f3fce93aaa294e9c`).
Package the fixture as record 20 with GCD2 libSystem (21), worker-capable
counted libobjc (24), and JSC2 (32). JSC1 in an otherwise identical package
must refuse the global queue bind before guest entry. The C-only worker above
still works with JSC1. A nonworker libobjc or an additionally **mapped**
Foundation provider must still refuse that bind with JSC2.

## SDK global property and JSExport client

[exports.m](exports.m) publishes two native `Store` objects and compares their
JS prototypes and identities. It passes a JS function and a string through a
protocol-declared selector, retains that function in Objective-C, writes it back
as a global, and calls it from JS to produce 42. It also checks reentrant
evaluation, JS catching a native-assigned exception, refusal of an incorrectly
typed argument, hidden non-exported methods, context teardown, and a fresh
global object. Two signed Block ABIs consume real `CGRect` values and return a
boolean and 16.5; the captured Block's installing frame has already returned.

Run `bash fixtures/darwin-javascriptcore/rebuild-exports.sh SDK OUTPUT` with
the same SDK as the Objective-C client. Package `exports.macho` with the same
records (20, 21, 23, 24, 29, 32). A successful guest writes
`JavaScriptCore native exports: PASS` and exits 0. The executable SHA-256 is
`0ff5b7aa78c34b0d3f756d59dc9edd881a93c0cdcafd259515a3f3e9bf8e08f6`.
