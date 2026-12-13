# Darwin diagnostics

## Apple System Log

`asl.macho` uses the 10.12 SDK with a 10.11 deployment target. The client
changes the input buffers after setting the sender and message, replaces a
value with its own borrowed pointer, and sends levels 3, 7 and 4. Only the
first and last reach guest stderr under the default Notice filter. The test
also cycles through 512 message allocations and releases before exit.

Space supports `Sender`, `Facility`, `Message` and numeric `Level` (0–7).
The single diagnostic sink emits one copy even with `ASL_OPT_STDERR`.
Queries and arbitrary fields are unsupported.

## Foundation `NSLog`

`nslog.macho` is an x86_64 macOS 10.12 SDK client. With no arguments after
`argv[0]`, Space should exit 0 and emit these two UTF-8 lines, each followed by LF:

```text
nslog literal
nslog 100%: first | café | from-description | (null) | fifth | stack-six
```

The first call has no variadic arguments. In the second, `%%` consumes none.
The format is in `rdi`. The six `%@` arguments are `@"first"` in `rsi`,
`@"café"` in `rdx`, a `LogProbe` instance in `rcx`, `nil` in `r8`, `@"fifth"`
in `r9`, and `@"stack-six"` at `[rsp+8]` on entry to `NSLog`. The override of
`-[NSObject description]` returns `@"from-description"` and records that it ran.
Before logging, the guest passes a separate `va_list` to
`-[NSString initWithFormat:arguments:]` and compares the UTF-8 result after
the variadic helper returns. Exit 4 means the string or callback was wrong.
It then sends `+[NSString stringWithFormat:]` the same literal format and six
arguments. The receiver, selector and format occupy `rdi`, `rsi` and `rdx`,
so the first three objects use `rcx`, `r8` and `r9`. On entry, `nil`, `@"fifth"`
and `@"stack-six"` are at `[rsp+8]`, `[rsp+16]` and `[rsp+24]`. The guest
retains the result, drains the autorelease pool and checks the UTF-8 bytes
and a fresh `description` callback. Failure exits 5 without logging.
Failure to allocate the instance exits 1; a missing logging callback exits 3.

Both NSString paths also check signed 32-bit `%d` mixed with `%@` before
logging. Each must call `description` again and produce exactly
`-42 | café | 0 | from-description | 2147483647 | -2147483648`. The negative
`-42` arrives in a register. `INT_MIN` is the sixth variadic argument, at
`[rsp+8]` on entry to `formatted` and `[rsp+24]` on entry to `stringWithFormat:`.
`INT_MAX` is in `r9d` for the helper and at `[rsp+16]` for the class method.
Failure exits 6 for `initWithFormat:arguments:` or 7 for `stringWithFormat:`.

Run `nslog.macho unsupported` as a separate process (`argc == 2`,
`argv[1] == "unsupported"`). Space should exit 127 without emitting **any**
bytes of the message, including `nslog refused:`. Darwin supports the format
`@"nslog refused: %@ %x"` and can log `nslog refused: first 2a`. If `NSLog`
returns, the client exits 2, never 127. Other arguments exit 64 without logging.

## Rebuild and inspect

From the repository root, use Clang, LLD and llvm-objdump 19.1.7 and the
[macOS 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect) at revision
`041600eda65c6a668f66cb7d56b7d1da3e8bcc93`:

```sh
bash fixtures/darwin-nslog/rebuild.sh \
  .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk \
  .amp/in/orb-backup/nslog-fixture/rebuilt
```

The script checks the imports, the three `NSLog` call sites, and stack stores
for `stringWithFormat:` and `NSLog` before comparing the binary byte-for-byte.
These are host checks, not a guest run. The image is 18,120 bytes, with SHA-256
`1ee4ebb569223c29d5e7ec7d0815fde5ba53d291ed22aa283f34e8dd410deb69`.
`LC_MAIN.entryoff` is `0x9c0` (`main(int argc, char **argv)`).

| Dylib ordinal | Dependency | Imports |
| --- | --- | --- |
| 1 | `/usr/lib/libobjc.A.dylib` | `_OBJC_CLASS_$_NSObject`, `_OBJC_METACLASS_$_NSObject`, `__objc_empty_cache`, `_objc_msgSend`, `_objc_autoreleasePoolPush` (lazy), `_objc_autoreleasePoolPop` (lazy) |
| 2 | `/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation` | `___CFConstantStringClassReference` (ten literal class pointers) |
| 3 | `/System/Library/Frameworks/Foundation.framework/Versions/C/Foundation` | `_OBJC_CLASS_$_NSString`, `_NSLog` (lazy) |
| 4 | `/usr/lib/libSystem.B.dylib` | `_strcmp` (lazy), `dyld_stub_binder` |

Link libobjc before CoreFoundation so the `NSObject` class and metaclass bind
to libobjc. Link CoreFoundation before Foundation so it owns the literal binds.
