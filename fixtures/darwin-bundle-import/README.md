# A bundled framework with CoreGraphics data and function imports

`RectProbe.app/Contents/MacOS/RectProbe` calls `_rect_checksum` in the bundled
`Frameworks/RectCheck.framework/Versions/A/RectCheck`. That function reads all
four `CGFloat` fields of the SDK-declared `CGRectNull` through the dylib's GOT.
It returns −1 unless the binary64 representations are exactly `(+∞, +∞, +0, +0)`
and the SDK function `CGRectIsNull(CGRectNull)` returns true. On success it
returns the unsigned 32-bit FNV-1a checksum of the argument bytes,
excluding the trailing NUL. It reads the FNV offset basis from a four-byte
literal after `__text`; the volatile read prevents clang from substituting an
immediate. Even an empty argument checks the rectangle and reads the literal.

| Arguments | Exact stdout (LF shown as `\n`) | Exit status |
| --- | --- | ---: |
| None (uses `Space`) | `c1c43225\n` | 0 |
| `Guest` | `64184d93\n` | 0 |
| One empty string | `811c9dc5\n` | 0 |
| Two or more arguments | Empty | 1 |

A failed field check or a false result from the imported function produces no
output and exit status 2. The table specifies expected guest behavior;
rebuilding the bundle verifies the artifacts, not the Space loader.

## Rebuild

Use Debian clang-19 and ld64.lld-19 (19.1.7) and the [SDK checkout](../darwin-cli/README.md#rebuild-and-check)
at `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`, including `MacOSX10.12.sdk/System/Library/Frameworks`.
From the repo root, rebuild the client and all linked dylib layouts and compare them byte-for-byte:

```bash
dir=fixtures/darwin-bundle-import
bash "$dir/rebuild.sh" .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk .amp/in/orb-backup/rect-probe/rebuilt
app=$dir/RectProbe.app/Contents
lib=$app/Frameworks/RectCheck.framework/Versions/A/RectCheck
llvm-otool-19 -l "$lib"
llvm-objdump-19 --macho --dylibs-used --rebase --bind --weak-bind --lazy-bind --indirect-symbols --exports-trie --disassemble "$lib"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$app/MacOS/RectProbe"
xxd -g1 -s 0x4000 -l 96 "$lib"
sha256sum "$app/MacOS/RectProbe" "$lib"
```

| Linked file | Bytes | SHA-256 |
| --- | ---: | --- |
| `RectProbe` | 12624 | `ba6743f2be40eef73ab4ef0273eb875413a7d9787d974d1c296e08c35a9ecb89` |
| `RectCheck` | 16696 | `1745d6e6f5c74a289bcb7f2ead4de6905b7f25bd46d9c9be50313fccdf6f89eb` |
| `RectCheck.stabs` | 16840 | `c2f0c90f2dc3187086524a05470113ac198b98629c1261b625138f6d95db1814` |
| `RectCheck.__got` | 12600 | `b0fb706c3fbacc92857ebe69c88bda4011acc546cd7102d1a12357f5ddffc912` |
| `RectCheck.__nl_symbol_ptr` | 12600 | `cff211aa056fb08dd2eba3348cce7deed60098974d33df5bb493e7ad4abc6308` |
| `RectCheck.__const` | 12656 | `07620d7e19e370427efa880fbb0762f5b1fb5462c1cc93803e1b756988237baa` |
| `RectCheck.__cfstring` | 12904 | `f5c0122f9cb156c13ad4b10243532667af2da88db753c18e6d09479b3545dacc` |
| `RectCheck.static-class` | 13000 | `1757adf00ba4c8368096b135e5b392e20fdca26c4b57cee841b0a0333c1c090e` |
| `RectCheck.class-load` | 13472 | `9ab4f88106a3d0bb340aaea63ea511d93948fb599089ea614e2c17e3b2e96ec5` |
| `RectCheck.category` | 13384 | `10eaa4448784e48208636e74889e71421c0a71e8b812afba8c4ed2b86867b3ea` |
| `RectCheck.protocol` | 12960 | `f860cd6d1678e008ba262a832fed0877b33f9ea254dde0494f44b9d6aff195e7` |
| `RectCheck.class-refs` | 14504 | `215078a5d9f5996c7ad642d33b3c60be458efeb583e5a4e801c3835d7663c111` |

`scripts/check-foreign-syscalls.sh` swaps only the dylib. With `-no_data_const`,
LLD puts `_CGRectNull` and `dyld_stub_binder` in `__DATA,__got`; adding
`-rename_section __DATA __got __DATA __nl_symbol_ptr` puts them in that section
instead. Both have a real `_CGRectIsNull` stub and lazy bind. A third, test-only
variant appends a zero slot to `__nl_symbol_ptr` with indirect index `0x40000000`
(ABSOLUTE, no bind), as seen in legacy Sparkle. `add-absolute-slot.py` constructs
that slot, not LLD. Every layout runs the same no-argument and `Guest` launches.

### Shared libSystem stack guard

`RectProbe.stack-guard` and `RectCheck.stack-guard` replace **both** images in
a copy of the bundle. The executable calls the framework's `guard_matches`
with the address and first word of its imported guard. The framework checks
that its own import has the same address and the same nonzero first word.
Neither image writes to the guard or prints its address or value.

The rebuild command above compiles `stack-guard.c` twice with
`-fstack-protector-all` and compares both linked files byte-for-byte. Inspect
the results with `llvm-objdump-19 --macho --bind --lazy-bind --disassemble
"$dir/RectProbe.stack-guard" "$dir/RectCheck.stack-guard"`: both have a
`__DATA,__got` bind to libSystem's `___stack_chk_guard`. Both `main` and
`guard_matches` save and check it before returning. Clang emits a lazy import
of `___stack_chk_fail` in each image; the fixture never induces a failure.

To stage and run it on macOS with x86_64 execution support, from the repo root:

```bash
dir=fixtures/darwin-bundle-import
work=$(mktemp -d)
cp -R "$dir/RectProbe.app" "$work/"
app=$work/RectProbe.app/Contents
cp "$dir/RectProbe.stack-guard" "$app/MacOS/RectProbe"
cp "$dir/RectCheck.stack-guard" "$app/Frameworks/RectCheck.framework/Versions/A/RectCheck"
"$app/MacOS/RectProbe"
```

Expected: stdout `OK\n`, exit 0. A zero word, a different address, or a
different word yields no stdout and exit 1. Exit 2 signals an output error.

### Default dispatch worker in the framework

[`dispatch-worker.c`](dispatch-worker.c) builds both images. Only `RectCheck`
imports `_dispatch_get_global_queue`, `_dispatch_async`, `__dispatch_main_q`
and `__NSConcreteStackBlock`. Its default-priority, zero-flags worker Block
captures the input and the executable's result receiver. The worker waits for
the submitting function to return, loads and consumes the framework's FNV-1a
offset basis, then posts a second Block capturing the computed hash to main.
The executable prints only from that receiver. No CoreGraphics or libobjc is
needed for this data-only case.

Stage the two variants instead of overwriting the baseline bundle:

```bash
dir=fixtures/darwin-bundle-import
work=.amp/in/orb-backup/framework-worker-client
mkdir -p "$work"
cp -R "$dir/RectProbe.app/." "$work/RectProbe.app"
app=$work/RectProbe.app/Contents
lib=$app/Frameworks/RectCheck.framework/Versions/A/RectCheck
cp "$dir/RectProbe.dispatch-worker" "$app/MacOS/RectProbe"
cp "$dir/RectCheck.dispatch-worker" "$lib"
```

On macOS (Intel or Rosetta), run `"$app/MacOS/RectProbe"` with no arguments,
`Guest`, or `''`. Expect the three checksums in the table above, exit 0 and no
stderr. Omit both Space flags: native `dispatch_main` need not use the entry
thread's stack, and fault mode deliberately terminates the guest.

For Space, pack `20:$work/RectProbe.app` and `21:$libsystem` (GCD2), where
`$libsystem` is the built flat provider. In one QEMU boot, require:

```text
space> darwinrun probe --space-fault
framework worker: faulting
darwin: process exit -1
space> darwinrun probe --space
c1c43225
darwin: process exit 0
space> darwinrun probe --space Guest
64184d93
darwin: process exit 0
```

`--space` requires stack locals in the launcher's 64 KiB regions at `0x60000000`
on entry, `0x61000000` in the worker, and `0x60000000` again in the main
completion. The corresponding failures exit 10, 11 and 12. Main polls an
atomic phase without syscalls before entering `dispatch_main`; an inline
worker or a worker deferred to the main queue times out (use a 40-second host
deadline). An inline completion fails the phase check. Every launch requires
fresh zeroed framework BSS and a restored data basis: after success the phase
is `draining` and the basis is zero. `--space-fault` checks the worker stack
and consumes the basis, then prints the marker and traps in the framework's
worker Block while main is still polling. The two following launches must
complete without restarting the VM.

**Spent-basis control:** in a disposable copy of the framework, verify the
four bytes at file offset `0x1078` are `c5 9d 1c 81` (`_basis` in `__data`),
then replace only those bytes with zero and repack. `darwinrun probe --space
Guest` must return to the shell with no checksum and exit 2 **from the worker**.
The original framework must still print `64184d93`. The pre-integration
loader instead refused even the unmodified pair before entry (`unsupported
framework fixup or import`, no process exit).

| Linked file | Bytes | SHA-256 |
| --- | ---: | --- |
| `RectCheck.dispatch-worker` | 8968 | `59bcd38d003918273ff537cc9fd1021f28c7065f581a43754b326daf080652d8` |
| `RectProbe.dispatch-worker` | 8704 | `89d018b72d073f767d740955b62a3853a3e90c5610c74b3645e514bdbec061cf` |

### CoreGraphics intersection on the framework worker

Keep `RectProbe.dispatch-worker` as the executable in the staged bundle above;
replace only the framework with `cp "$dir/RectCheck.geometry-worker" "$lib"`.
The framework's global-queue Block calls `CGRectIntersection` on
`(-4, 3, 15, 10)` and `(2, -5, 12, 12)` (x, y, width, height). It checks for
origin `(2, 3)` and size `(9, 4)`. Any mismatch exits 13 without printing or
queuing the main completion. On success the same completion prints the FNV-1a
checksum: `c1c43225\n` by default, `64184d93\n` for `Guest`, or `811c9dc5\n`
for `''`, each with exit 0.

`llvm-objdump-19 --macho --lazy-bind --disassemble "$dir/RectCheck.geometry-worker"`
shows the call to the `_CGRectIntersection` stub inside `___enqueue_block_invoke`
and two packed two-double comparisons before the completion is queued. Neither
`RectProbe.dispatch-worker` nor `RectCheck.dispatch-worker` imports CoreGraphics.
The geometry framework is 9040 bytes, SHA-256
`10734ba9252aeef8dd964a80237c96a32710d2342b4f5cbae771e1992834f5c3`.

### Local STABS debug map

`RectCheck.stabs` is an unmodified LLD link of the same `rect.c` compiled with
`-g`. `llvm-nm-19 -apx "$dir/RectCheck.stabs"` shows six local debug records:
`N_SO`, `N_OSO`, `N_STSYM`, two `N_FUN` entries, and the closing `N_SO`.
The compiler's debug path flags reduce the source name to `./rect.c`. LLD's
`-oso_prefix` leaves just `rect.o`, and `ZERO_AR_DATE=1` zeros its `N_OSO`
timestamp. No debug object or dSYM is needed to launch the bundle.

`LC_DYSYMTAB` assigns indices 0–7 to locals, 8 to the `_rect_checksum` export,
and 9–11 to imports. The unchanged client must print `c1c43225` then `64184d93`
on two launches in one boot. In a separate boot the gate moves only `N_OSO`
across the local/external boundary, leaving the real export, imports and
indirect-symbol indices in place. The loader must refuse the framework before
entry: the shell reports `cannot bind library`, without a checksum or process
exit. This checks that the loader ignores local metadata, not that it can use
the debug map for source-level debugging.

### Classic rebase table

`RectCheck.__const` has the same imports and install name as `RectCheck.__got`.
Its `RECT_REBASE_TABLE` build reads both FNV parameters through a 16-byte
`__DATA,__const` table. The two unslid pointer values (`0x1610`, `0x1614`)
address the offset basis and prime in `__TEXT,__literals`. After the CoreGraphics
checks, `_rect_checksum` loads the pointers at `0x1598` and `0x15a1` and
dereferences them at `0x159f` and `0x15a8`. Both values feed the checksum loop.

LLD emits the classic rebase stream `11 21 10 70 08 52 00 00` at `0x3000`:
one lazy-pointer rebase at `0x2010`, then two contiguous table rebases at
`0x2020` and `0x2028`. The lazy pointer later binds to `_CGRectIsNull`; neither
table pointer has a bind. Inspect with:

```bash
llvm-objdump-19 --macho --rebase --bind --lazy-bind --disassemble "$dir/RectCheck.__const"
```

### CoreFoundation constant strings

`RectCheck.__cfstring` replaces only the bundled framework. It exports the same
`_rect_checksum` entry but uses `CFSTR("OPEN")` for the default argument and
`CFSTR("DONE")` for arguments starting with `G`. Compile `cfstring.c` at `-O0`:
at `-O2`, clang can replace both strings with immediate integers and eliminate
the records. Inspect the actual linked bytes and uses:

```bash
llvm-otool-19 -s __DATA __cfstring "$dir/RectCheck.__cfstring"
llvm-objdump-19 --macho --rebase --bind --lazy-bind --disassemble "$dir/RectCheck.__cfstring"
```

The two 32-byte `__DATA,__cfstring` records at `0x2030` and `0x2050` bind
their first word to ordinal 1, CoreFoundation's `___CFConstantStringClassReference`.
Each has ASCII flags `0x7c8` and length four. The pointer at offset 16 is
rebased from `0x17fe` (`DONE`) or `0x1803` (`OPEN`) in `__TEXT,__cstring`.
The framework passes the selected record itself to `object_getClass`, checks
that the result equals the bound `isa` and that its name is `__NSCFConstantString`.
It calls `objc_lookUpClass("NSObject")` and checks the returned class's name,
then sends `length` to the selected literal and checks the result against the
record's length. Both the lookup name and the selector are C strings in the
framework's `__TEXT,__cstring`; this x86_64 Space dispatch check requires no
`__objc_*` section or Foundation dependency. On success, the client prints
the four rebased backing bytes as hex, not a hardcoded success marker.

Run `KERNEL_BIN=/path/to/kernel.bin bash scripts/check-foreign-syscalls.sh`.
The default and `Guest` launches must print `4f50454e` and `444f4e45`, both
with exit 0. Between them, `darwinrun probe symbols` reads the framework's
own symbol and string tables and prints `4c494e4b` after finding its defined
`_rect_checksum`. `darwinrun probe linkedit` passes the same segment's start
to `objc_lookUpClass`. Linker metadata is readable but cannot supply an Objective-C name. The provider
must exit 127 without output or a CPU fault; a returned lookup gives exit 2
instead. A separate boot omits only CoreFoundation: it must name the missing
provider before app entry.

### Framework-owned Objective-C class

`RectCheck.static-class` defines `RectFingerprint`, a hidden Objective-C root
class. The only exported symbol is `_rect_checksum`. It looks up the class by
name, checks that `MissingRectFingerprint` is absent, and sends `checksum:` to
the returned class. The guest class method computes a 32-bit DJB2 hash; the
unchanged client should print `0e1c0631` for `Space` and `0d45b12d` for `Guest`,
both with exit 0. A failed lookup check gives exit 2 instead.

Clang and LLD emit the metadata directly, without section renaming, categories,
`+load`, ARC, or chained fixups. In `__TEXT`, `__objc_methname` has flags `0x2`.
In `__DATA`, `__objc_data`, `__objc_const`, and `__objc_imageinfo` have flags 0;
`__objc_selrefs` has `0x10000005` and `__objc_classlist` has `0x10000000`.
Class names and the method type encoding are in `__TEXT,__cstring`.

Ordinal 1 is `/usr/lib/libobjc.A.dylib`: `_objc_lookUpClass` binds lazily,
`_objc_msgSend` binds through `__got`, and `__objc_empty_cache` binds into both
class and metaclass records in `__objc_data`. Ordinal 2 is
`/usr/lib/libSystem.B.dylib` for `dyld_stub_binder`. No Foundation provider is
needed. Inspect sections, method metadata, and fixups with:

```bash
llvm-otool-19 -l -ov "$dir/RectCheck.static-class"
llvm-objdump-19 --macho --rebase --bind --lazy-bind --disassemble "$dir/RectCheck.static-class"
```

### Public class and metaclass imports

Replace both binaries with `RectProbe.public-class` and `RectCheck.public-class`.
The [SDK source](public-class.m) is compiled once as the executable and again
as the framework. The framework exports `PublicProbe` at `0x1010` and its
metaclass at `0x1038` in `__DATA,__objc_data`. The executable imports the class
into `__objc_classrefs` and the metaclass into `__got`; neither is a function
stub. After comparing the imported metaclass with `object_getClass` of the
looked-up class, the client sends a message through its direct class reference.
The framework method returns `3 * input + 1`: no argument gives exit **1** and
`A` gives exit **196**. A failed metaclass identity check returns **2**.

`rebuild.sh` compares both linked files byte-for-byte. `check-foreign-syscalls.sh`
checks both exits in one QEMU boot and checks refusal *before guest entry* for
inconsistent names, record bounds, class/metaclass kinds, trie addresses and
call sites. The original Sparkle release uses `__TEXT,__objc_classname` for
`SUUpdater`; this SDK fixture uses `__TEXT,__cstring`. Neither section is
accepted as a class record, and the loader does not expose arbitrary data exports.

### Framework-owned `+load`

`RectCheck.class-load` uses the same executable and provider pair (libSystem
and libobjc). `RectLoadChild` inherits from `RectLoadMiddle`, which inherits
from `RectLoadParent`. Only the child and parent define `+load`. Clang emits
the child's hook before the parent's: the two rebased pointers in
`__DATA,__objc_nlclslist` are child (`0x20e0`) then parent (`0x2068`), the
reverse of the required call order. Inspect the order without patching the image:

```bash
llvm-otool-19 -s __DATA __objc_nlclslist "$dir/RectCheck.class-load"
llvm-nm-19 -n "$dir/RectCheck.class-load" | grep 's _OBJC_CLASS_'
```

The parent must advance the framework's trace from `1` to `0x12`; the child
must then advance it to `0x123`. Each IMP checks that `self` is its own non-nil
class and `_cmd` spells `load`. Wrong arguments, duplicate calls (including
an inherited call on the intermediate class), or wrong order set the trace to zero. The
first call from `main` reads this state without sending an Objective-C message.
It returns −1 unless the trace is complete (no stdout, exit 2); on success
it consumes the trace by setting it to zero and hashes the input with seed
`0x123`. Two launches in the same boot must print `acea350f` (`Space`) and
`ac13e00b` (`Guest`), each with exit 0. Reusing the first launch's data or
skipping the second launch's hooks cannot satisfy both checks.

### Category on a provider-owned class

`RectCheck.category` adds `NSObject(RectCheck)` without defining a class. The
category's `-init` returns nil, unlike the provider's implementation, which
returns the receiver. The probe requires the override on both an allocated
`NSObject` and Foundation's `NSBundle` singleton. It also checks the untouched
`-executablePath` and `-UTF8String` methods still yield an absolute path.

The class and instance methods use the same selector, `rectChecksum:receiver:`.
Both compare `self` with the receiver passed as an argument. The instance IMP
hashes the input on both objects; the class IMP on the `NSBundle` class must
instead return the first input byte plus 17. The gate expects the `Space` hash
(`0e1c0631`), then exit 127 with no output for an unimplemented `-rectMissing`,
then the `Guest` hash (`0d45b12d`) after relaunch in the same boot.

Inspect with `llvm-otool-19 -ov "$dir/RectCheck.category"` and
`llvm-objdump-19 --macho --rebase --bind "$dir/RectCheck.category"`. The sole
`__DATA,__objc_catlist` slot at `0x20f0` (flags `0x10000000`) rebases to the
64-byte category record at `0x2080` in `__objc_const`. Its class slot at `0x2088`
binds to libobjc's `_OBJC_CLASS_$_NSObject`. The instance and class method lists
at `0x2028` and `0x2060` use 24-byte entries. There are no protocols,
properties, `__objc_classrefs`, or category `+load` hooks.

### Named protocols

`RectCheck.protocol` declares two protocols. Each launch compares the result
of `objc_getProtocol` with both compiled `@protocol` identities, checks their
names via `protocol_getName`, and checks a missing lookup. The unchanged client
prints `00000001`, `00000000` and `00000002` for `RectReadable`, `RectMissing`
and `RectWritable` respectively, each with exit 0.

LLD preserves coalesced section flags (`0x1000000b`) on the list and references,
but resolves the weak private definitions locally. The linked dylib has no weak
bind stream. `llvm-objdump-19 --macho --rebase --weak-bind "$dir/RectCheck.protocol"`
shows the list at `0x20e8` and references at `0x20f8`. Both pairs of slots
rebase to the same two 96-byte protocol records in `__data`.

### Direct class references, lexical `super`, and instance storage

`RectCheck.class-refs` sends `mainBundle` to the imported `NSBundle` class
and allocates two instances of the framework's `RectLeaf` class. The probe
checks the singleton and leaf identities against independent class lookups.
`RectLeaf` inherits `-superWordFor:` from `RectMiddle`. Its compiled `[super
wordFor:receiver]` must start at `RectBase`, the superclass of **RectMiddle**.
Starting at the dynamic receiver's superclass instead finds the middle
override, which returns zero. The base IMP also checks that `self` is the
expected object; dispatch with the other instance as the argument must give zero.

| `__DATA` section | Unslid address + size | Flags | What the linked code uses |
| --- | --- | --- | --- |
| `__objc_classrefs` | `0x2478 + 16` | `0x10000000` | First slot binds to Foundation (ordinal 2), `_OBJC_CLASS_$_NSBundle`; second rebases to the local `RectLeaf` at `0x2150`. |
| `__objc_superrefs` | `0x2450 + 8` | `0x10000000` | Rebases to `RectMiddle` at `0x20d8`. The super call uses libobjc's `_objc_msgSendSuper2` (lazy bind at `0x2010`). |
| `__objc_ivar` | `0x2030 + 8` | `0` | Holds the **offset** 8, not a pointer. Both accessor IMPs load it before reading or writing the four-byte `word` on `self`. |
| `__bss` | `0x24b8 + 4` | `1` | The volatile `launched` word must be zero on entry and is set to one. The zerofill section has file offset zero; its VM extent falls inside the padded `__DATA` segment (`vmaddr = fileoff = 0x2000`, `vmsize = filesize = 0x1000`). This is not a test of segments with an unbacked tail. |

```bash
f=$dir/RectCheck.class-refs
llvm-otool-19 -l "$f"
llvm-nm-19 -n "$f"
llvm-objdump-19 --macho --rebase --bind --lazy-bind --disassemble "$f"
```

The new instances must have distinct addresses and zero initial words. After
they receive a DJB2 hash and its complement, the probe reads *both* back through
the super send and combines the high half of the first with the low half of
the second. The unchanged client prints `0e1cf9ce` for `Space` and `0d454ed2`
for `Guest`, each with exit 0, in one boot. A stale BSS word on the second launch
instead gives no output and exit 2. A separate boot omits only Foundation and
must name the missing provider without reporting a guest exit.

## Loader contract

The executable has two `LC_LOAD_DYLIB` commands: `@rpath/RectCheck.framework/Versions/A/RectCheck`
(ordinal 1, lazy `_rect_checksum`) and `/usr/lib/libSystem.B.dylib` (ordinal 2,
lazy `_putchar` and nonlazy `dyld_stub_binder`). Its runpath is
`@executable_path/../Frameworks`. It does not import CoreGraphics.

`RectCheck` has 14 load commands (1304 bytes), in order: four `LC_SEGMENT_64`,
`LC_DYLD_INFO_ONLY`, `LC_SYMTAB`, `LC_DYSYMTAB`, `LC_ID_DYLIB`, `LC_UUID`,
`LC_VERSION_MIN_MACOSX` (10.12), two `LC_LOAD_DYLIB`, `LC_FUNCTION_STARTS`,
and `LC_DATA_IN_CODE`. Its install name matches the client's ordinal 1. Its
own dependency ordinals are:

1. `/System/Library/Frameworks/CoreGraphics.framework/Versions/A/CoreGraphics` (compatibility 64.0.0, current 1070.13.0).
2. `/usr/lib/libSystem.B.dylib` (compatibility 1.0.0, current 1238.0.0), for `dyld_stub_binder`.

`-headerpad 1000` keeps the function on the second 4 KiB page. Segment and
section file offsets equal their unslid VM addresses. Sizes below are hex;
protections are the unmodified linker output, not a claim about guest mappings.

| Segment | Start | VM/file size | Init/max protection | Sections |
| --- | ---: | ---: | --- | --- |
| `__TEXT` | `0x0000` | `0x2000` | RX/RX | `__text` `0x1540+0x93`; `__stubs` `0x15d4+0x6`; `__stub_helper` `0x15dc+0x1a`; `__literals` `0x1600+0x4` |
| `__DATA_CONST` | `0x2000` | `0x1000` | RW/RW, `SG_READ_ONLY` | `__got` `0x2000+0x10` |
| `__DATA` | `0x3000` | `0x1000` | RW/RW | `__la_symbol_ptr` `0x3000+0x8`; `__data` `0x3008+0x8` |
| `__LINKEDIT` | `0x4000` | `0x138` | R/R | None |

After checking the fields, `_rect_checksum` passes the 32-byte rectangle by
value on the stack. Its `callq` at `0x158f` targets LLD's six-byte `_CGRectIsNull`
stub at `0x15d4` (`ff 25 26 1a 00 00`), which jumps indirectly through `0x3000`.
That slot initially contains `0x15ec`, the per-symbol entry in `__stub_helper`.
If the function returns true in `%al`, `movl` at `0x1598` reads `c5 9d 1c 81`
from `0x1600`: clang emits `__literal4` and LLD places it in `__literals`.

### `LC_DYLD_INFO_ONLY` streams

| Stream | File offset | Bytes | Decoded operation |
| --- | ---: | ---: | --- |
| Rebase | `0x4000` | 8 | Rebase the pointer at `__DATA+0` (`0x3000`). |
| Bind | `0x4008` | 40 | Bind `__DATA_CONST+0` to ordinal 1 `_CGRectNull`; bind the next pointer (`+8`) to ordinal 2 `dyld_stub_binder`. Both addends are zero. |
| Weak bind | 0 | 0 | None. |
| Lazy bind | `0x4030` | 24 | Bind `__DATA+0` to ordinal 1 `_CGRectIsNull`. |
| Export trie | `0x4048` | 24 | Only `_rect_checksum` at `0x1540`. |

Raw streams in file order, including padding (no chained fixups):

```text
rebase: 11 22 00 51 00 00 00 00
bind:   40 5f 43 47 52 65 63 74 4e 75 6c 6c 00 51 11 71
        00 90 40 64 79 6c 64 5f 73 74 75 62 5f 62 69 6e
        64 65 72 00 51 12 90 00
lazy:   72 00 11 40 5f 43 47 52 65 63 74 49 73 4e 75 6c
        6c 00 90 00 00 00 00 00
export: 00 01 5f 72 65 63 74 5f 63 68 65 63 6b 73 75 6d
        00 12 03 00 c0 2a 00 00
```
