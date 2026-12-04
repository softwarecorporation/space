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
