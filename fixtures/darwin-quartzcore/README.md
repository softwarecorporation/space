# QuartzCore transition properties

[quartzcore.m](quartzcore.m) is an x86_64 macOS 10.12 Objective-C client. It
creates two `CATransition` instances with `+animation` and changes their
properties independently. It tests property values, not a rendered animation.
It takes no arguments or stdin. Expected success lines on the Space serial
console, once per invocation:

```text
QuartzCore CATransition: PASS
darwin: process exit 0
```

The first line is the client's entire stdout (including LF); stderr is empty.
The second line is the launcher's exit report. Checks 1–6 exit before `puts`.

| Failure exit | Condition required to pass |
| --- | --- |
| 1 | Both factory results are non-nil and distinct. |
| 2 | Both initially have type `fade` and nil subtype. |
| 3 | The four exported constants answer `UTF8String` with `fade`, `push`, `fromLeft`, and `fromRight`. |
| 4 | After setting the first to `push`/`fromLeft`, the second still has its defaults. |
| 5 | After setting the second to `push`/`fromRight`, the first still has `push`/`fromLeft`. |
| 6 | After resetting the first to `fade`/nil, the second still has `push`/`fromRight`. |
| 7 | Writing the success line must succeed. |
| 8 | Named lookup finds the actual class and its `CAAnimation` superclass. |

With `custom` as its only argument the same client tries to assign a direction
constant as the transition type. This is outside Space's supported setters:
Space must exit 127, not return to the caller (exit 9) or change another object.

For every non-nil property value the client sends `UTF8String` and compares
the returned bytes, rather than assuming pointer equality or interpreting an
object address as a C string. The client uses manual reference counting:
`+animation` does not transfer ownership, so the client does not release its
results. This short-lived executable neither creates nor drains a pool and
does not test autorelease or property-copy lifetime.

## Rebuild and inspect

Use Clang and LLD 19.1.7 with the [macOS 10.12 sparse SDK](../darwin-cli/README.md#rebuild-and-check)
at `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. Starting with that checkout
and the [AppKit fixture's transitive SDK headers](../darwin-appkit/README.md#rebuild-and-inspect), run:

```bash
work=.amp/in/orb-backup/apple-cli
git -C "$work/apple-sdks" sparse-checkout add \
  MacOSX10.12.sdk/System/Library/Frameworks/{QuartzCore,CoreImage,CoreVideo}.framework
bash fixtures/darwin-quartzcore/rebuild.sh \
  "$work/apple-sdks/MacOSX10.12.sdk" .amp/in/orb-backup/quartzcore-client/rebuilt
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind fixtures/darwin-quartzcore/quartzcore.macho
```

The script compiles against public SDK headers and links against SDK stubs.
QuartzCore's stub re-exports CoreImage and CoreVideo; neither appears in the
client's load commands. `cmp` verifies the 13,536-byte executable against the
included fixture (SHA-256 `b71e6a29c0fd5e0791c26624acc06f3102241acec4cc68bafc570dc5fc28e008`).

| Ordinal | `LC_LOAD_DYLIB` | Ordinary binds | Lazy binds |
| --- | --- | --- | --- |
| 1 | `/System/Library/Frameworks/QuartzCore.framework/Versions/A/QuartzCore` | `_OBJC_CLASS_$_CATransition` in `__objc_classrefs`; `_kCATransitionFade`, `_kCATransitionPush`, `_kCATransitionFromLeft`, `_kCATransitionFromRight` in `__got` | None |
| 2 | `/usr/lib/libobjc.A.dylib` | `_objc_msgSend` in `__got` | `_objc_lookUpClass`, `_class_getSuperclass`, `_object_getClass` |
| 3 | `/usr/lib/libSystem.B.dylib` | `dyld_stub_binder` in `__got` | `_puts`, `_strcmp` |

The transition constants are **data symbols**: binding supplies the address
of an `NSString * const` slot, not the value the client messages. There is no
Foundation class import, constant-string literal, ARC helper or direct
Foundation load. The binary and bind table establish the client contract;
guest execution is a separate check.

## QuartzCore with dispatch and XML Foundation

[transition-worker.m](transition-worker.m) creates one transition on main
and another inside a Block submitted to the default global queue. The Block
checks both `currentThread` and `mainThread`; a main-queue callback cannot
pass. Both objects must start at `fade`/nil. Main sets `push`/`fromLeft` and
the worker sets `reveal`/`fromRight`. They wait until both are configured,
then each parses a separate UTF-8 `NSString` with `NSXMLDocument` and selects
its element by XPath. The selected name must equal the expected UTF-8 bytes
and the transition's type; the subtype is checked separately. Finally main
resets its transition to `fade`/nil while the worker's is still live. The
worker must still read `reveal`/`fromRight`. This tests properties and XML
parsing, not animation scheduling or drawing.

The same rebuild command above reproduces `transition-worker.macho`. Its SDK
load commands are libobjc, Foundation, QuartzCore and libSystem, in that
order. XML2 is a runtime dependency of XML Foundation, not a dylib import
from the client. Neither CoreFoundation nor AppKit is needed.

For the worker checkpoint, package record 20 with libSystem (21), `XFD2` +
`FXW1` XML Foundation (23), counted libobjc (24), `QCW1` QuartzCore (33,
tag at offset 4092), and the `XML2` + `XMW1` parser (43). In the linked
foreign-syscall harness, run:

```bash
run_linked quartz-xml-worker "$SPACE_DIR/fixtures/darwin-quartzcore/transition-worker.macho" \
  'darwinrun transitions\ndarwinrun transitions\n' "$libsystem" \
  "23:$BUILD_DIR/foundation-xml.bin" "24:$BUILD_DIR/libobjc.bin" \
  "33:$BUILD_DIR/quartzcore.bin" "43:$BUILD_DIR/xml.bin"
```

Required transcript for that checkpoint:

```text
space> darwinrun transitions
QuartzCore XML worker: push/fromLeft and reveal/fromRight stayed independent
darwin: process exit 0
space> darwinrun transitions
QuartzCore XML worker: push/fromLeft and reveal/fromRight stayed independent
darwin: process exit 0
space> halt
```

The preceding XML-dispatch kernel with unmarked QuartzCore refuses this
client before entry: each launch produces only `darwin: unresolved symbol
or unsupported fixup`, with no process exit line. The original main-only
`quartzcore.macho` exits 0 with the same kernel and providers.
