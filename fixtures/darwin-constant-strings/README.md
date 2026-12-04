# Objective-C constant strings

| Invocation | Expected stdout | Expected result |
| --- | --- | --- |
| `constant-strings.macho` | `constant strings ok` followed by LF | Exit 0 |
| `constant-strings.macho out-of-range` | Empty | Space reports 127; the message must not return |
| `constant-strings.macho cache-limit` | `constant strings cache-limit ok` followed by LF | Exit 0 on Space |
| `constant-strings.macho cache-limit reverse` | `constant strings cache-limit ok` followed by LF | Exit 0 on a fresh Space activation |

The second mode sends `characterAtIndex:4` to a four-unit string. On macOS
this raises an uncaught range exception; Space has no Cocoa exception runtime.
The client never returns 127 itself. If the send returns, the client exits 12.
Unrecognized arguments exit 64 with no output.

The default mode saves the `UTF8String` pointers from two distinct wide literals,
`@"🚀\0Z"` and `@"é€"`. It compares the first pointer's bytes before and after
converting the second literal, then converts the first literal again and rechecks
the saved second pointer. A shared conversion buffer fails this check. Failure
codes for the default mode:

| Status | Check that failed |
| --- | --- |
| 1 | `@"Key"` length or indexed UTF-16 units |
| 2 | `UTF8String` of `@"Key"` (including the terminator) |
| 3 | Empty literal length |
| 4 | `@"🚀\0Z"` length or indexed units: `D83D DE80 0000 005A` |
| 5 | UTF-8 `getCString:maxLength:encoding:` rejected the exact fit (7 bytes) |
| 6 | Wrong bytes: expected `F0 9F 9A 80 00 5A 00` |
| 7 | The same conversion accepted a maximum of 6 bytes |
| 8 | `puts` failed |
| 9 | `UTF8String` of `@"🚀\0Z"` did not match all seven bytes |
| 10 | `UTF8String` of `@"é€"` did not match `C3 A9 E2 82 AC 00` |
| 11 | A saved pointer no longer held its literal's bytes after another conversion |

## Space cache-limit gate

The 4096-byte cache for wide literals is a **Space per-process limit**, not an
NSString requirement. The no-argument mode does not depend on the limit. Run
`cache-limit` and then `cache-limit reverse` as two separate process launches
of the same executable. No reboot or binary change should be needed.

| `UTF8String` request, in order | UTF-16 units | UTF-8 bytes, including terminator | Expected result |
| --- | ---: | ---: | --- |
| 1536 euro signs | 1536 | 4609 | NULL even with an empty cache (failure code 13 if non-NULL) |
| 640 euro signs | 640 | 1921 | All bytes match (14 otherwise) |
| 512 `αβ` pairs followed by `A` | 1025 | 2050 | All bytes match (15 otherwise) |
| 512 `αβ` pairs followed by `B` | 1025 | 2050 | NULL because the other entries are live (16 if non-NULL) |

After the final refusal the client rereads both saved pointers, including their
terminators (17 on mismatch). On the `reverse` launch, `B` must now fit and
`A` must fail. This distinguishes fresh capacity from hits on old entries. The
client uses only Objective-C messages and the returned pointers.

## Rebuild

Rebuild on Linux using Clang, LLD and llvm-objdump 19.1.7 and the
[macOS 10.12 SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect)
at `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```sh
bash fixtures/darwin-constant-strings/rebuild.sh \
  .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk \
  .amp/in/orb-backup/constant-strings-client/rebuilt
```

CoreFoundation is linked first (dylib ordinal 1), so the eight clang-emitted
`__cfstring` class pointers bind to its `___CFConstantStringClassReference`,
as in Spectacle, not Foundation's re-export. The rebuild checks those binds,
the libobjc dispatch bind, and the unoptimized disassembly: one `length` send,
two `characterAtIndex:` send sites (including the negative mode), eight `UTF8String`
sends and two `getCString:maxLength:encoding:` sends. It then compares the
executable byte-for-byte with the fixture. These are host checks, not a guest run.
