# NSNumber scalar factories and getters

`check` compares `+[NSNumber numberWithBool:]` for `YES` and `NO` with
`kCFBooleanTrue` and `kCFBooleanFalse` by identity. An integer zero must read
as false via `boolValue` and as zero via `intValue`, just as the false Boolean
does. The client makes no pointer comparison between the two zeros.

| Factory and input | What the client checks |
| --- | --- |
| `numberWithInt:-123456789` | `intValue` and `doubleValue` both preserve the negative value. |
| `numberWithUnsignedLong:0xfedcba9876543211UL` | `unsignedLongValue` preserves every bit, including the low bits lost in a double. `doubleValue` returns the correctly rounded positive value, not a signed reinterpretation. |
| `numberWithDouble:-0x1.c800000000001p+3` | `doubleValue` returns the exact fraction, one double-precision step below −14.25. Narrowing to float would lose that step. |

The client retains the fractional number, copies it, releases the retained
reference, reads the copy, then releases it. It compares values, not copy
addresses, class names, tag bits, type encodings or retain counts.

The separate `cf-long.macho check` fixture holds 144 different integers
(−16 through 127) at once. It copies each value, balances a CF retain and
release, and reads the copies in reverse order through both NSNumber and
`CFNumberGetValue`. It also checks equality and hash across signed, unsigned
and double factories without requiring the same object address. `numberWithInteger:`
and `integerValue` round-trip signed LP64 values, including `LONG_MIN` and a
negative integer that binary64 cannot represent exactly.

Space supplies those integers as immutable objects in CoreFoundation's
read-only image. `cf-long.macho controls` fills all 64 writable CF slots with
data, confirms the endpoint integers remain available and checks that −17,
unsigned 128 and a double still fail to box until a slot is released. That
capacity is a Space implementation limit, not an SDK guarantee.

`pressure.macho pressure` imports AppKit to select the large graphical arena.
With one CF slot free, boxing a number leaves that slot available to CFData.
With every slot occupied, the client boxes 80 distinct wide signed values,
plus unsigned and fractional dictionary values. After draining the factory
pool it reads the surviving owners via CF and Objective-C and round-trips the
JSON numbers. `pressure.macho legacy` expects nil at slot exhaustion with the
previous Foundation or CoreFoundation in the same graphical launch.

## macOS and Space results

* `check`: the included Mach-O printed `NSNumber: PASS` and exited **0** on
  macOS 27.2 and Space under QEMU.
* `unsupported`: the client writes the first line below before sending
  `descriptionWithLocale:nil` to the integer −73. On macOS it received the
  string `-73`, printed the second line and exited **90**:

  ```text
  NSNumber: sending descriptionWithLocale:
  NSNumber: descriptionWithLocale: returned -73
  ```

  Space printed only the first line and stopped the guest with exit **127**.
* Missing, extra or unknown arguments: no stdout, exit **64**.

Every output line ends in LF.

## Rebuild and inspect

From the repository root, use Clang/LLD 19.1.7 and the local [macOS 10.12
SDK](../darwin-appkit/README.md#rebuild-and-inspect) at revision
`041600eda65c6a668f66cb7d56b7d1da3e8bcc93`:

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/number/fixture/rebuild
bash fixtures/darwin-number/rebuild.sh "$sdk" "$out"
sha256sum "$out/number.macho"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/number.macho"
```

`rebuild.sh` compares the rebuilt x86_64 PIE with the included 13,544-byte
executable (SHA-256 `2fbd6110154a45aad934407b947b2526ccb7a68fbbdc461ad4078b0c8120c96e`).

| Ordinal | Dylib | Imported symbols |
| --- | --- | --- |
| 1 | libobjc | `_objc_msgSend` |
| 2 | Foundation | `_OBJC_CLASS_$_NSNumber` |
| 3 | CoreFoundation | `_kCFBooleanTrue`, `_kCFBooleanFalse` |
| 4 | libSystem | `dyld_stub_binder`, `_puts`, `_strcmp`, `_write` |
