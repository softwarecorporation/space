# Darwin checked integer formatting

`sprintf-check.macho` is an x86_64 macOS 10.12 PIE that calls libSystem's
`___sprintf_chk` through a volatile function pointer. Run with `check` to
print `Darwin sprintf check: PASS` followed by LF and exit 0. Failed checks
return a status instead of printing PASS.

| Failure status | Format and expected behavior |
| --- | --- |
| 3 | Sparkle-style digest loop: `%02x` with `SIZE_MAX`, at successive two-byte offsets. Each call returns 2; the final text is `0001090a0f102b3c4d5e6f708091a2b3c4d5e6ff`. |
| 4 | `%u\|%d\|%X\|%08x\|%5u\|%%\|%u` returns 50 with an exact bound of 51. The first two values (`UINT_MAX`, `INT_MIN`) travel in registers; the other four travel on the stack. `%%` must not consume the final argument. |
| 5 | `%04u` with value 7 and bound 5 writes `0007` and NUL, returning 4. |

After every successful call, including each loop iteration, the client checks
all 96 backing bytes: the guard before the destination, the text and its NUL,
and every remaining guard. The oracle reads volatile bytes and does not call
another formatter. Status 1 means bad arguments; status 6 means `puts` failed.

`overflow` repeats the `%04u` call with bound 4: the digits fit, but their NUL
does not. The backing array still has room, so only the explicit check can
reject the call. Expect fatal termination and no PASS. If the call returns,
the fixture exits 2. The client does not synthesize a signal or fatal status.

## Rebuild

Use Debian Clang and LLD 19.1.7 with the [pinned macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check).
From the repository root:

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-sprintf-check/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/rebuilt-sprintf-check"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/rebuilt-sprintf-check/sprintf-check.macho"
```

The script compares the executable byte-for-byte with the fixture (12,800
bytes; SHA-256 `2541e774bbe645ec59633f1b2469a1103db1d7f642e194c4a15de5377c61873b`).
Its sole dylib is `/usr/lib/libSystem.B.dylib`. `___sprintf_chk` and
`dyld_stub_binder` are ordinary GOT binds; `_puts` and `_strcmp` are lazy binds.
