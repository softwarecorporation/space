# JavaScriptCore C API guest provider

This is a bounded Darwin ABI adapter around [MicroQuickJS at `7dbcb77`](https://github.com/bellard/mquickjs/tree/7dbcb772e3370951dda120de9ce38a749b5ca6eb), not Apple's JavaScriptCore engine. Build from a local Git repository containing that commit. The build archives the pinned tree rather than compiling the working tree; it neither downloads the engine nor links a guest libc. The hosted ROM generator requires Linux C headers and Clang. The guest uses the generated ROM, upstream interpreter, decimal and math code, `support.c` and Clang's nonlocal-jump intrinsics. Upstream license notices travel in the image.

```sh
CLANG=clang-19 bash scripts/build-darwin-javascriptcore.sh "$MQUICKJS_DIR" target/javascriptcore.bin
python3 services/darwin-javascriptcore/check-image.py target/javascriptcore.bin
```

The Linux x86_64 check maps the actual flat file RX at `0x5000c000` and anonymous zeroed RW/NX storage at `0x60012000`. It calls the seven C functions via the `SPDYLIB1` table. This checks their ABI and permissions in that process, not Darwin loader enforcement. Both regions have a 256 KiB maximum. The guest activation owns the writable region, must start it zeroed, and must not share it with another activation. The C adapter needs no system calls, heap allocator, or privileged entry points.

## Public C surface

The contract follows the macOS 10.12 SDK headers [`JSBase.h`, `JSContextRef.h`, `JSStringRef.h` and `JSValueRef.h`](https://github.com/phracker/MacOSX-SDKs/tree/041600eda65c6a668f66cb7d56b7d1da3e8bcc93/MacOSX10.12.sdk/System/Library/Frameworks/JavaScriptCore.framework/Versions/A/Headers), within these limits:

| Export (Mach-O name) | Behavior |
|---|---|
| `_JSGlobalContextCreate`, `_JSGlobalContextRelease` | One live context per activation, default global class only. Globals persist across evaluations; release invalidates **all** its value handles. A subsequent create starts a fresh global object. |
| `_JSStringCreateWithUTF8CString`, `_JSStringRelease` | Copy a valid, NUL-terminated UTF-8 input. Eight independent string slots, up to 8,191 bytes each. Return NULL on refusal; release returns the slot. Strings are not context-owned. |
| `_JSEvaluateScript` | Returns a rooted handle to the script completion value, including JS `undefined`. A NULL receiver selects the global object. Accepts a live object receiver and optional source URL. Nonpositive starting lines clamp to one; a starting line above one is explicitly refused. |
| `_JSValueToNumber`, `_JSValueIsNumber` | Type testing does not coerce. Conversion calls the engine's numeric conversion, including object coercion. An exception returns NaN, not zero. A NaN without an exception is also a legitimate numeric result. |

Main and a dispatch worker can share the same C context. Each evaluation runs to completion before the other thread can enter the engine. The caller keeps the context and strings alive until both threads finish with them. A `JSC1` provider permits this only without libobjc. `JSC2` also permits the Objective-C bridge with counted, worker-capable libobjc. Both tags require the full RX size at offset 4088, at least two pages. Neither tag makes Foundation or any other mapped provider worker-compatible.

Initialize the optional exception output to NULL before an operation. On a throw, evaluation returns NULL (conversion returns NaN), and the output receives a rooted handle to the thrown JS value. Success leaves the output alone. Handles are opaque, must not be dereferenced, and must not be used after release, even if a subsequent allocation reuses the address. Passing a wrong context is not a way to recover an exception.

The engine heap is 176 KiB. A context has 510 slots for returned values and reported exceptions, rooted across moving GC and retained until release. Two other roots are reserved at creation: an exhaustion error and actual JS `undefined`. When no result slot remains, evaluation reports the exhaustion error **before executing** the script. A conversion that throws when the table is already full reports the exhaustion error instead of allocating a new exception handle.

The engine supports its strict, mostly ES5 [language subset](https://github.com/bellard/mquickjs/blob/7dbcb772e3370951dda120de9ce38a749b5ca6eb/README.md#javascript-subset-reference) and the globals in `globals.c`, not full ECMAScript or WebKit. The private native closure is not a JS global. There is no system I/O, timer, concurrent context, or JIT. The ROM generator's “Too many properties” diagnostic means it caps some property hash tables at the upstream 64-byte alignment; it still emits the properties.

## Global properties and native callbacks

`JSContext` keyed subscripting reads/writes the actual engine global object. The bridge accepts string keys up to 255 UTF-8 bytes (without embedded NUL) and these values: nil (`undefined`), a JSValue from this context, an NSString, an instance with exported methods, or a Block with a supported signature. A read returns a rooted JSValue, including for an absent property. `toObject` recovers the original native receiver or Block from its wrapper; this is not a general Cocoa collection or primitive boxing API. Unsupported conversions report a JS exception.

For guest executable/bundled library classes, the bridge reads static ObjC2 protocols on the class and its superclasses. Required instance methods in a protocol that directly adopts `JSExport` become callable methods on a per-class JS prototype; ordinary methods are not exposed. Extended protocol types describe conversions, and the winning implementation's type string must agree with the native calling convention. A selector such as `store:withName:` becomes `storeWithName`. This slice supports zero to two `JSValue *`/`NSString *` arguments and `void`/`JSValue *` returns; JS strings going to native methods use the selected CoreFoundation provider's main-thread ASCII conversion. It does not implement automatic JSExport properties, optional/class methods, constructor inheritance, `JSExportAs`, or arbitrary type encodings.

Block signatures are matched by encoding, not variable name. `double (^)(CGRect)` and `BOOL (^)(CGRect, CGRect)` receive by-value x86_64 CGRect arguments assembled from JS `x`, `y`, `width`, and `height` properties. The bridge copies the Block using libSystem before publishing the closure. Native receivers, copied Blocks and their JS wrappers stay rooted until context teardown, including after a global is replaced so that saved JS references remain valid. Limits per context: 32 native bindings and 64 distinct method/Block closures, at most 16 exported methods per class. These also consume value roots. An object that itself retains a JSValue can keep the context alive; its owner must break that cycle.

MicroQuickJS serializes calls from different guest threads. A native callback may call back into the VM synchronously on the same main/worker stack; it must not wait for another thread to enter that VM. The callback gets its own temporary `context.exception`; assigning a value there throws it back to JS on return without overwriting the caller's prior exception. This adds no worker mappings or imports.

## Internal Objective-C bridge helpers

The context owns a list of all its returned `JSValue` wrappers. A wrapper's owner and rooted handle never change after publication. A caller that retains a wrapper retains its owning context; final context deallocation releases the engine and each wrapper's allocation. This avoids a cycle and keeps a retained result usable after the caller drops its context reference. Unretained results, including values read from `exception`, can be borrowed while the context is owned even if another thread clears the property. Neither the bounded libobjc arena nor the handle table recycles individual slots during that context's lifetime.

Initialization serializes acquisition of the sole engine. List publication and the shared exception property are atomic; the setter accepts nil or a wrapper returned by this context, not arbitrary foreign objects. Successful evaluations do not clear the last exception. Callers that need a particular exception paired with their own evaluation must coordinate access to this shared property, or use the C API's per-call exception output.

`exceptionHandler` is a per-context copy property. An uncaught exception from `evaluateScript:` or `toDouble` calls the current Block on the calling thread, with the context and its rooted thrown value. The result remains JS `undefined` or NaN, respectively. By default the handler sends `setException:`. A custom handler controls whether to update that property; nil suppresses delivery without clearing an earlier exception. This notification runs **after** the engine call; it is not a callback from within the JS interpreter.

The setter copies the new Block before publishing it and releases the old one afterward; context teardown releases the installed Block. Delivery pins the installed Block across replacement and calls it outside both locks, so it can re-enter evaluation. A getter for a copied heap Block returns an autoreleased snapshot: use a pool on the calling thread, as required by the guest libobjc. The default's callable global Block is shared and allocated only on its first lookup (32 bytes per activation, no context capture). As with any copy property, a handler that captures its owning context strongly must be cleared to break the cycle. These methods do not expand the loader's existing worker admission rules.

`bridge_string(const char *, size_t)` shares the string pool and copies exactly the supplied UTF-8 bytes (no terminator required). It returns NULL for a NULL input, a length above 8,191 or a full pool. Use `JSStringRelease` after evaluation. For scripts containing a literal zero byte the adapter feeds an equivalent hex escape to the engine lexer, which otherwise treats zero as EOF. Source columns and the spelling of regular expressions are not preserved across that normalization. The public C-string constructor still stops at the first NUL.

`bridge_undefined(ctx)` returns the same reserved JS `undefined` handle throughout the lifetime of that context, even if the table is full. `bridge_is_undefined(ctx, value)` tests the actual JS value in any live handle, not its address. A NULL context produces NULL/false respectively. These helpers are for code linked into this provider, not Mach-O imports.
