# Foundation `NSAssertionHandler`

`assertion-handler.macho` uses the public macOS 10.12 SDK headers. Each mode checks
that two sends of `+[NSAssertionHandler currentHandler]` in one execution return
the same non-nil pointer and that `object_getClass(handler)` equals the non-nil
result of `objc_getClass("NSAssertionHandler")`. It does not compare pointers
across launches. A second SDK client, [substitution.m](substitution.m), checks
the handler stored in `[[NSThread currentThread] threadDictionary]`.

## Guest acceptance

Run each invocation separately. Require the corresponding line (including LF)
as well as the outcome: a guest that stops before printing the failure
description has not passed.

| Invocation | Expected guest output | Outcome |
| --- | --- | --- |
| `assertion-handler.macho function-pass` | `NSCAssert pass` | Exit 0 |
| `assertion-handler.macho function-fail` | `NSCAssert failure: function 100% stopped` | Guest terminates inside the handler |
| `assertion-handler.macho method-pass` | `NSAssert pass` | Exit 0 |
| `assertion-handler.macho method-fail` | `NSAssert failure: method 100% stopped` | Guest terminates inside the handler |
| `substitution.macho` | `Assertion handler substitution: PASS` | Exit 0 |

Neither `NSCAssert continued after failure` nor `NSAssert continued after failure`
may appear. If a handler returns, the client prints the corresponding marker
and exits 90 (function) or 91 (method). Exit 1 means the handler was nil or
changed; 2 means the class check failed; 4 means a pass marker write failed;
64 means invalid arguments. This tests termination, not exception creation,
catching, or unwinding.

The pass modes evaluate the SDK's `NSCAssert` and `NSAssert` macros. The
intentional failure modes send the public failure methods with literal names. In the
method case `_cmd` and `self` come from `+[AssertionProbe check:fail:]`.
Both descriptions use only literals, `%%` and `%@`. At x86_64 method entry:

| Failure selector | Format string | First `%@` | Second `%@` |
| --- | --- | --- | --- |
| `handleFailureInFunction:file:lineNumber:description:` | `r9` | `[rsp+8]` | `[rsp+16]` |
| `handleFailureInMethod:object:file:lineNumber:description:` | `[rsp+8]` | `[rsp+16]` | `[rsp+24]` |

### Replacement, ownership and removal

`substitution.macho` binds the Foundation data symbol `_NSAssertionHandlerKey`
and installs a guest subclass under that key *before* the first `currentHandler`.
After the guest releases its reference, both failing SDK macros call the installed
overrides and return. Removing the entry runs `dealloc` exactly once. The next
lookup installs a default in that same dictionary; replacing it with another
custom handler and removing it creates a fresh default on the next lookup. The
client keeps the first default retained while comparing identities.

On Space, package record 20 with libSystem (21), Foundation (23), counted libobjc
(24) and CoreFoundation (29); with XML Foundation also include XML2 (43). In QEMU
`darwinrun assert` prints the substitution pass line and exits 0 with either
Foundation image. With the earlier plain image the new data bind is refused before
entry. The default failure modes still print the diagnostics above and exit 127.

### Concurrent provider check (Linux x86_64)

```sh
f=fixtures/darwin-assertion-handler
# out contains the built plain/XML Foundation images; objc points to libobjc.bin.
clang-19 -fno-pie -no-pie -O2 -Wall -Wextra -Werror -pthread \
  "$f/check-worker.c" "$f/worker-system.S" \
  -Wl,--section-start=.test_system=0x50000000 -o "$out/check-worker"
timeout 10 "$out/check-worker" "$out/foundation.bin" "$objc"
timeout 10 "$out/check-worker" "$out/foundation-xml.bin" "$objc"
```

Two pthreads send messages through the built libobjc and Foundation images.
Only `___error` context identity and `calloc` are supplied by the host. The
threads hold distinct defaults; replacing and removing the worker's handler
does not change the main handler. A new worker default is stored at the public
key. Like other mutable dictionary clients, callers must coordinate access if
they share one thread's dictionary. This check does not launch a Space dispatch
worker or admit a Foundation worker import.

## Rebuild and inspect

From the repository root with Clang, LLD and LLVM tools 19.1.7 and the
[macOS 10.12 SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`:

```sh
work=.amp/in/orb-backup/apple-cli
out=$work/assertion-handler-rebuild
bash fixtures/darwin-assertion-handler/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/assertion-handler.macho"
llvm-objdump-19 --macho -d "$out/assertion-handler.macho"
sha256sum "$out/assertion-handler.macho"
```

[rebuild.sh](rebuild.sh) contains the exact compile and link commands and
compares both clients byte-for-byte with their fixtures. It maps `__FILE__` to the
source basename so the checkout path does not enter either binary. `substitution.macho`
is 19,104 bytes; SHA-256 `2f544fc5cb43e45a413c9c62ff42d33854b9206314597231333457bede7fbf6e`.
`assertion-handler.macho` is 14,048 bytes; SHA-256
`d403d31a42bd029dd26b5b6a287870d249b551e3ba36be595bb5d6038ad6064a`. Its imports are:

| Ordinal | Dependency | Binds |
| ---: | --- | --- |
| 1 | `/usr/lib/libobjc.A.dylib` | `_objc_msgSend`, `_OBJC_CLASS_$_NSObject`, `_OBJC_METACLASS_$_NSObject`, `__objc_empty_cache`; lazy `_objc_getClass`, `_object_getClass` |
| 2 | `/System/Library/Frameworks/Foundation.framework/Versions/C/Foundation` | `_OBJC_CLASS_$_NSAssertionHandler`, `_OBJC_CLASS_$_NSString` in `__objc_classrefs` |
| 3 | `/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation` | `___CFConstantStringClassReference` for eleven literal objects |
| 4 | `/usr/lib/libSystem.B.dylib` | `dyld_stub_binder`; lazy `_puts`, `_strcmp` |

The client does not import `NSLog`: the provider must render the descriptions.
