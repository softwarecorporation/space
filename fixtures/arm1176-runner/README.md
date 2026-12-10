# Running an upstream ARM core inside Space

This probe builds [S5LBox's MIT-licensed ARM1176 interpreter](https://github.com/j0shua-SYSON/S5LBox/tree/e2da92f6c8a97bf5a2dec72fc3378e46fc721fc5/core/src/arm) into an x86_64 user executable. QEMU boots **x86_64 Space**; Space's existing linked Mach-O loader runs the probe at CPL3. ARM instructions are interpreted by S5LBox inside that process, not by a host-side ARM emulator. The SDK supplies headers and link stubs at build time, not a runtime or an Apple kernel. The builder writes the upstream license beside the executable; keep them together.

`runner.macho <guest-file>` reads a call vector from the guest filesystem. Its header is seven little-endian 32-bit words: region count, entry address (low bit selects Thumb), initial r0, r1, r2, instruction budget and aligned result offset in data. Next comes one 4 KiB page of input data, then the regions. Each region has three 32-bit words (guest address, byte count, permissions: 1 for read, 5 for read/execute) followed by its bytes. They must not overlap. Returning to `0xffff0000` prints r0 and the selected data word.

Only executable regions can be fetched. The data page at `0x100000` and stack at `0x200000` are writable, not executable. Each vector starts in ARM user mode and allows at most 16,384 steps. A translated Mach-O process gets 32,768 steps for startup (including its initializer) and another 32,768 only on delivery of a focused input frame. A nonreturning turn exits with `ARM budget exhausted`. A denied memory access ends the process; an exception or change out of user mode ends execution before another instruction. The CPU does not install exception handlers, emulate devices or resolve imports.

The pinned core's VFP11 unit runs on the existing x86_64 guest CPU, with fresh registers at ARM entry. Loads and stores use the same checked bus as integer instructions. The [Sudoku gate](../../scripts/check-arm1176-sudoku.py) executes the original cell-size calculation from `-[ZBBoardView drawRect:]` (`0x2f04..0x2f2b`), including PC-relative literals. A 157.5 by 250.5 frame gives 17.5 by 22.5 cells. Changing the guest rounding mode gives adjacent binary32 results for 1/9. An out-of-range store and a user write to FPEXC still fail. These vectors do not invoke UIKit or draw a board.

For Objective-C calls the vector harness supplies a cell and binds the release's `_objc_msgSend` lazy pointer to a [guest ARM routine](../../services/darwin-armv6-msgsend.S). The CPU executes the release stub and the routine as ordinary ARM code. For the cell vectors, the routine compares selector names in the original instance method list and tail-calls the matching implementation with the original arguments. These vectors use unconnected records: they do not follow on-disk superclass names. They do not invoke the app's entry point or simulate a UI event.

## Ordinary launch

The builder also produces `arm1176-v1.translator` for boot record 45. Its eight-byte `SPARMv1\0` header frames an x86_64 Mach-O. Record 20 holds the ARM executable selected for `darwinrun`, not the translator or a vector. This build reads only record 20 through the activation-scoped copy trap; it never opens an argument as a pathname. It marshals the shell arguments, empty environment and selected `executable_path=` string into a 32-bit guest stack.

The [loader](../../services/darwin-armv6-macho.c) recognizes preferred-address, little-endian ARMv6 Mach-O with an A32 `LC_UNIXTHREAD` entry. It reads each undefined symbol's library ordinal. The runner resolves the **install name and symbol together**, including for lazy/non-lazy pointer slots and external, non-PC-relative long `ARM_RELOC_VANILLA` fixups. It writes guest addresses only to validated writable targets. External data references retain their in-place addend, which must stay inside the exported object. Unresolved references stop launch before entry; the runner does not patch stubs or invoke the host's libraries.

`libSystem.B.dylib` supplies `__exit`, ARM `memset`, and one writable 32-bit `errno` for this single-threaded process. `libobjc.A.dylib` supplies the limited direct-method `_objc_msgSend` described above. The [fixture](dynamic-exit.S) wraps Clang-compiled iPhone ARMv6 code in a classic executable because current LLD does not link ARM32 Mach-O. The [ordinal client](ordinal-client.c) fills two bytes at a relocated `errno+1`, checks the word through the non-lazy `errno` slot, and sends a message to an instance whose method consumes both its field and an argument. Ordinary launches exit 40, 56 with two extra arguments, and 40 on a fresh launch. Clearing the relocation addend makes the same client exit 1; assigning the send to libSystem refuses entry.

The four Objective-C send entries share one guest method search. `objc_msgSendSuper` starts at the class in `objc_super` and passes the original receiver to the method. For structure results, `objc_msgSend_stret` and `objc_msgSendSuper_stret` preserve the hidden result pointer. Compiled clients check a returned structure containing the original receiver, selector, register argument and stack argument. The super-send clients give the receiver an empty subclass method table so an ordinary send cannot pass in its place.

For unchanged Sudoku, preflight resolves **108 of 108 reference records**. CoreSurface is the first required library without a provider. Neither ordinary nor focused launch reaches the CRT entry or applies the 36 external relocations. The toolchain libgcc install name is also absent. Neither owns a reference record; both load commands remain mandatory.

The [offline owner check](check-class-owners.py) matches each import ordinal to an exact 1A543a dylib ID and its external definition table. All 18 class dependency slots (including the already supported pool) name `N_ABS | N_EXT` symbols with value zero. A zero is not an Objective-C receiver. The binder accepts a zero-addend external long relocation only when the corresponding guest class is in the selected provider tables; `__cls_refs` is connected separately. No mapping or new permission is needed for an absolute zero.

| Owner in Sudoku | Bound class dependencies |
|---|---|
| UIKit | UIApplication, UINavigationBar, UIWindow, UIHardware, UIView, UIAlertSheet |
| CoreFoundation | NSObject (two slots), NSArray, NSMutableArray, NSMutableDictionary; guest implementations in Foundation |
| Foundation | NSAutoreleasePool, NSNumber, NSKeyedArchiver, NSKeyedUnarchiver, NSFileManager, NSBundle |
| libobjc.A.dylib | Protocol |

The [SDK clients](check-objc1.py) read the zero slot, then send `class`, `alloc`, `retain` and `retainCount` through the independent connected receiver. The existing UIKit geometry, navigation and event clients exercise the limited provider methods; this does not establish a full UIKit implementation. No new entry is made for UIResponder, which the guest implements but Sudoku does not import as a dependency.

**Selected bundle files.** `mainBundle.bundlePath` uses the flat `.app` path from the activation, not `argv[0]`. Top-level resource lookup, existence and directory enumeration see only the selected SPBFILE1 rows and their implied directories. The guest uses the existing path-at trap; it cannot open a host directory. Paths are bounded to 191 printable ASCII bytes. Enumeration of a directory of files preserves selection order; nested traversal is not implemented. The dictionary copies string keys (up to eight), retains values, balances replacement and removal, and releases remaining entries at teardown. The keyed archive classes have their `NSCoder` parent and 72-byte instance layouts. Their file APIs explicitly stop the guest; neither forged success nor synthesized save data is available.

The [SDK gate](check-foundation-files.py) extracts the unchanged `gameDataExists` and `pathToDataFile` IMPs (`0x527c..0x53ab`), selector and class refs, send stub and CFSTRs into a separate guest. Selecting `game.dat` changes the observed predicate from false to true without changing its code. Reordering two selected original puzzle files changes enumeration order. The [SDK driver](files-sdk.m) also verifies dictionary ownership and archive refusal. This is not a board launch.

**Alert sheets.** The [owner check](check-class-owners.py) reads the 1A543a `UIAlertSheet : UIView` class, its 96-byte layout and its method signatures from UIKit. The link word at `0x601c` is zero; the receiver at `0x8018` is a class. The sheet assigns its delegate at byte 28, retains its context at byte 44, and retains the title, body and one or two button labels separately. No label, button object or dim window is fabricated in a fragile ivar.

Configuration does not present anything. `popupAlertAnimated:` immediately draws the sheet above managed window content on the active focused work surface; it does not implement animation, SpringBoard windows or general alert-sheet layout. Buttons use zero-based default indices and one-based delegate tags. While a sheet is shown it owns pointer contacts; keyboard events cannot reach the covered view. Dismissal releases the presentation retain and repaints the content. The [navigation gate](check-navigation.py) checks scanout at both scales, uses the original `alertEvent:` and `alertSheet:buttonClicked:` IMPs, and distinguishes the Yes callback's `newGame` send from No and OK. Its board receiver is an observer, not a game generator. Missing focus refuses popup even if the alert was configured and the window has a writable surface.

**Arrays.** On 1A543a, CoreFoundation's `NSArray` and `NSMutableArray` have four-byte public instances. Space keeps their elements in the Foundation RW/NX region, not inside the fragile object. Each nonempty array leases one of three stores of 128 guest references. Insertion retains each occurrence; deallocation releases each occurrence and returns the store. Only the mutable subclass implements `addObject:`. `initWithArray:` copies the references, not the backing. A factory result is autoreleased through the current guest pool.

The [SDK client](array-sdk.m) executes Sudoku's two original argument sequences and sends (`0x2ab0..0x2acb`, `0x2b5c..0x2b6f`) on the connected array receiver. It reads back the original Yes/No and OK CFSTRs in order, then drains the pool. This tests buttons, not `UIAlertSheet`. Another client appends to an 80-element array and reads indices 79 and 80. An independent loop appends 81 elements one at a time and reads the final element in one process turn. It reuses three constant objects: it does not allocate 81 cell instances or run `initCells`.

**Constant strings.** The [loader](../../services/darwin-armv6-macho.c) accepts a zero-addend external long relocation at the `isa` of each 16-byte record in `__DATA,__const` or `__DATA,__cfstring`. Each record must describe `0x7c8` ASCII with a bounded length and trailing NUL in a read-only C-string section. After binding, descriptors and class/method tables are read-only and non-executable; only [guest methods](../../services/darwin-armv6-cfstring.c) are executable. The [SDK check](check-cfstring.py) reads a compiler-emitted literal and, in a separate executable, the 18 original Sudoku records and their bytes. Neither UTF-16 nor mutable strings are supported by this ARM profile.

**Owner evidence.** Sudoku imports `___CFConstantStringClassReference` from CoreFoundation, current version 410.0.0 and compatibility 150.0.0. `--cf-owner` checks the ARMv6 CoreFoundation in the [1A543a restore](https://ipsw.me/download/iPhone1,1/1A543a) ramdisk `694-5259-38.dmg` (dylib SHA-256 `9db8612f16772e2593b5ac2dca7dedace149b8ec518c3b045bae0057dc01f46e`). It defines that symbol as external `__DATA,__data` at `0x383e73b8`. The install name and versions agree; the ramdisk build timestamp `1182292708` differs from the client's `1180212516`. This is an offline ABI check, not loading or authenticating Apple code at runtime. The binder uses the declared ordinal, full install name, compatibility version and checked relocation site; it never uses Apple's address.

At `0x4e2c`, `-[SudokuController print_board]` calls the `_printf` stub (`0x5f84`, slot `0x60e4`) with the format `"%d "` in `r0` and a cell value in `r1`. The row newline calls `_putchar` directly. The [formatter](printf.c) is compiled for `armv6-apple-ios2.0`: for word-sized conversions the first three variadic arguments occupy `r1`–`r3`, followed by words on the caller's stack. It accepts literals, `%%`, `%d`, `%i`, `%u`, `%x`, `%X`, `%s`, and `%c`. Floats, lengths, widths, flags, `%n`, and incomplete conversions return `-1` with `EINVAL` before output. No native formatter receives a guest format, pointer, or `va_list`. Successful calls return the byte count; output denied by the serial grant returns `-1` and `EACCES`. String reads and formatting consume the usual guest bus and instruction budget.

The [ARM client gate](check-heap.py) separately executes the release's original `print_board` method, literal and stubs at their original addresses on a fixture receiver. It verifies all 81 printed values, including `-7` and `64`. This is serial stdout, not the graphical board or a full release launch.

When `fopen` returns null, `-[SudokuController load:]` calls the `_perror` stub (`0x48b8` → `0x5f74`, slot `0x60e0`). The [ARM veneer](perror.S) measures an optional prefix on the checked bus. The translator snapshots it before calling Space's linked Darwin `perror` with ARM `errno`; no ARM pointer is passed to libc. A prefix over 127 bytes uses temporary storage from the translator's bounded libSystem heap and can fail with `ENOMEM`. Output uses the activation's stderr, not the kernel console. The [SDK client](stdio-client.c) checks literal, null, empty, long and unterminated prefixes, errno from actual file failures, and unknown error numbers. With `--no-serial-kernel`, it emits nothing and exits 73 only after reading `EACCES` from ARM `errno`.

The [ARM heap](guest-heap.h) reuses one 4 KiB page at a process-only guest address, `0x210000`. `malloc` returns a 16-byte-aligned guest pointer, or null with `ENOMEM` when no contiguous run fits. Zero bytes requests the minimum allocation. Only live object bytes are readable or writable; the heap is never executable. `free(NULL)` does nothing. Other frees require a live allocation start. An invalid free terminates this activation. Address reuse follows ordinary C pointer semantics: a stale address cannot be distinguished from a later live allocation at the same address.

The [ARM client gate](check-heap.py) checks independent contents, reuse, fragmentation, refusal, and denied access. With the original archive it also runs the unchanged `init_board` and `free_board` instructions and both import stubs on a fixture receiver. It writes and verifies 81 distinct words in nine allocated rows, checks that `free_board` cleared the receiver field, then allocates the whole page. This executes two methods, not the release entry or a UI.

`-[SudokuController load:]` opens its supplied path with `"r"` at `0x48a0`, requests 1024 one-byte items at `0x48cc` and closes the stream at `0x49b0`. The [read-only adapter](resource-stream.h) accepts `r` and `rb` and delegates to Space's linked Darwin libSystem. Only exact selected bundle paths can supply data: no disk search, writable open or private `/tmp` access. The two streams have independent descriptors, offsets and EOF/error flags. ARM can inspect the 16-byte Darwin `FILE` prefix but cannot change it or see the translator's stream pointer. Close invalidates the ARM handle, even if a later open reuses its descriptor.

The [SDK client gate](check-resource-stdio.py) checks simultaneous opens of the same file, partial items, EOF, reopen, stale handles, read-size overflow, denied writes, and absent or unselected paths. When given the release bundle it also hashes two original puzzle files through guest `fread`. This is a separate client, not a Sudoku launch or proof of Foundation directory enumeration.

The release's call at `0x4968` passes a byte pointer in r0; the store at `0x4970` uses the 32-bit result. Space's [ARM implementation](atoi.c) reads the decimal prefix from guest memory in the initial C locale. It follows [Darwin's base-10 conversion](https://github.com/apple-oss-distributions/Libc/blob/Libc-391.5.22/stdlib/FreeBSD/atoi.c.patch) and [32-bit range and error rules](https://github.com/apple-oss-distributions/Libc/blob/Libc-391.5.22/stdlib/FreeBSD/strtol.c): successful conversion preserves errno, no digits gives zero and EINVAL, and overflow gives the signed limit and ERANGE. The [separate ARM caller](atoi-client.S) prints result and errno through `putchar`. A nondigit in the last readable byte stops conversion; a digit there requires another read and faults. No host libc call, stream, or board parser is involved.

Sudoku's `_putchar` stub (`0x5f94`) and lazy slot (`0x60e8`) name libSystem. The [ARM veneer](putchar.S) passes the low byte of its `int` argument on the guest stack to `write(1, p, 1)`. Only that veneer's syscall site and one-byte stdout call are accepted. The translator reads the byte through the checked ARM bus and writes it through Space's linked Darwin libSystem, with the activation's serial authority. Success returns the unsigned byte; failure returns `EOF` and sets ARM `errno`. This is unbuffered stdout, not a general ARM `write` or `FILE` implementation.

The [compiled client](termination-client.c), in both A32 and Thumb mode, calls `putchar` with `-61`, `0x1a9` and `0x10a`. QEMU serial receives `c3 a9 0a` (`é` and a newline); the client exits 81 only after checking each return and unchanged `errno`. For the denial control, build a test kernel with `cap-serial()` omitted from `run-supervisor`'s `realm-grants` and pass it to `check-arm1176-macho.py --no-serial-kernel`. The same client produces no output and exits 82 after checking `EOF` and `EACCES` from the first write.

Sudoku calls `CGRectContainsPoint` at `0x43d4` with a rectangle in `r0..r3` and a point on the stack. The [ARM guest implementation](../../services/darwin-armv6-geometry.c) uses single-precision geometry and needs no compositor access. The [iPhone SDK client](point-client.c) checks interior and boundary points, reversed extents, zero width and a NaN coordinate. The minimum edges count as inside, the maximum edges as outside, matching the native macOS CoreGraphics checks. Binding the same name to libSystem instead refuses entry. This does not dispatch a touch or select a live cell.

### What precedes UIKit

The first image-global store in Sudoku's CRT is at `0x2374`: it writes `argc` to `0x7000` in `__DATA__,__common`. It then publishes `NXArgv`, `environ` and `__progname` at `0x7004`, `0x7008` and `0x700c`. This is a separate segment from `__DATA`. The loader now accepts a fileless `__DATA__` containing one `S_ZEROFILL` section named `__common`. Only the section extent becomes RW/NX, not the page around it. Ordinary main-image `N_SECT` definitions in this section need no binding; their section, address, name and descriptor are checked. This does not export storage to other images or enable interposition.

With `--legacy-crt /path/to/iphone-dev/csu/crt1.o`, the [fixture](crt-common.S) executes the original startup and basename instructions from the [pinned public object](https://github.com/NickThePowerful/iphone-dev/blob/f3ba993a2e2eb80bc51c84fee5bccdf209a60697/csu/crt1.o). The test compares those instruction ranges with Sudoku's bytes. After the four writes, a [compiled ARM observer](crt-common.c) reads the globals and checks the actual argument vector, environment and basename pointer. It exits 51, 143 with arguments `A Z`, and 51 on a fresh launch. Fetching an instruction from common storage and reading the first byte past the section are denied. This is a standalone CRT-prefix test, not an execution of Sudoku. It hands off to the observer **before** the CRT reads the libSystem `_mach_init_routine` slot (`0x60f4` in Sudoku). The separate pthread test below retains both hook calls.

The [contemporary UIKit header](https://github.com/NickThePowerful/iphone-dev/blob/f3ba993a2e2eb80bc51c84fee5bccdf209a60697/include/include/UIKit/UIKit.h#L55) takes three arguments, the last an Objective-C object. This is not the later [four-argument SDK API](https://github.com/theos/sdks/blob/0222fd5413cf4b9af096f37b4621afa2688572f7/iPhoneOS9.3.sdk/System/Library/Frameworks/UIKit.framework/Headers/UIApplication.h#L396) taking principal and delegate **names**. In the release, `main` first sends `alloc` and `init` to create an `NSAutoreleasePool`. It then loads the `Sudoku` class reference at `0x8004`, sends `class` and passes the result in `r2` to `UIApplicationMain` at `0x25a4`. There is no separate delegate argument. The Objective-C 1 class record at `0x85c8` names `UIApplication` as its superclass. Its instance methods include `applicationDidFinishLaunching:` (`0x2cf8`) and `applicationWillTerminate` **without a colon** (`0x2d44`). On disk the class-reference slots still point to names, not usable class objects.

### ObjC1 class identity

Apple's [old runtime](https://github.com/apple-oss-distributions/objc4/blob/d7f895253b88f5e6ac5d45cbaa830d8d9d10146d/runtime/objc-runtime-old.m#L1205-L1312) reads class definitions from modules and replaces class-reference names with class pointers. Its [superclass connection rules](https://github.com/apple-oss-distributions/objc4/blob/d7f895253b88f5e6ac5d45cbaa830d8d9d10146d/runtime/objc-class-old.m#L1797-L1822) distinguish classes from metaclasses: a subclass metaclass inherits from its parent's metaclass, and a root metaclass inherits from its root class. This is public layout and behavior evidence, not identification of the exact libobjc shipped on the phone.

Space's [bounded reader](../../services/darwin-armv6-objc1.c) connects up to 16 classes defined in one preferred-address image with version-7 modules. It validates the local graph, names, single method lists and executable IMP addresses before writing any guest fixup. It seals the ObjC records read-only before entry. A matching `LC_LOAD_DYLIB` for `/System/Library/Frameworks/Foundation.framework/Foundation` (compatibility 300.0.0, as in the release) selects a [Space-built ARM provider](../../services/darwin-armv6-foundation.c). It contributes `NSObject`, `NSAutoreleasePool`, the array classes and the number classes. The reader uses their linked ARM addresses, names, parent links and instance sizes, not class definitions supplied by the test harness. Missing parents and duplicate class names are errors. This does not load Apple dylibs, intern selectors globally, attach categories, run class initialization hooks, or forward unknown messages.

The [class-send gate](check-objc1.py) extracts the original `0x2580..0x259b` instructions, PC-relative literals and `0x5dc4` stub from the digest-checked release at test time. It executes them **in a separate ARM executable**, using a local `CheckChild` class and a [compiled `+[CheckRoot class]`](objc1-class.m). The child has no matching method. The observer sees the child class address (`0x8080`) in `r2` and checks the metaclass links, exiting 93. Compiling the IMP to return the metaclass instead changes the result to exit 1. A missing superclass, cycle, invalid IMP and invalid class-name pointer refuse entry; a selector miss faults, as does a store to the connected class.

The Foundation variant executes the original `main` prefix (`0x2534..0x259b`), including the two pool sends, and branches to an [ARM observer](foundation-client.c) **before** `UIApplicationMain`. The executable defines just one `CheckChild : NSObject`, with no methods. In two layouts its `+[NSObject class]` result in `r2` follows the child record to its new address. The observer checks the parent/metaclass links, object `isa`, zeroed storage and `init` identity. Then it drains an inner pool, verifies only its objects become reusable, releases the outer pool, and verifies a retained object stays live until its balancing release. Both layouts exit 95. Omitting the Foundation dependency reports `CheckChild requires superclass NSObject`; requesting an unsupported compatibility version also refuses entry.

Provider IMPs execute in guest RX memory; class, method and selector data are R/NX. The single-threaded arena is a fresh 4,608-byte RW/NX region per activation. It admits 16 simultaneous objects of up to 96 bytes each, four nested pools, and 32 pending releases across them. Exhausting the arena returns nil; an invalid pool operation or exceeding the queue or nesting limit faults. `drain` and non-GC pool `release` send `release` to pending objects newest first. An object's final `release` sends `dealloc`. There is no host allocation, process-global pool, general allocator or garbage collector. The controls exercise the last slot and the first refusal for all three capacities, a write to the provider root, and draining the wrong pool.

**Pool link dependency versus receiver.** Foundation from the [iPhone OS 1.0 1A543a restore](https://ipsw.me/download/iPhone1,1/1A543a) matches the release's install name, timestamp `1180212645`, current version `610.0.0` and compatibility `300.0.0` (dylib SHA-256 `572af84d8c66991aa87083eb4d20cfa2fe94d755113a2baf2f01434f0681ac98`). Its `.objc_class_name_NSAutoreleasePool` nlist has `N_ABS|N_EXT`, section 0, value **0**. This is a link dependency, not a class pointer or a nullable implementation. Sudoku has a zero-addend external `ARM_RELOC_VANILLA` targeting `__DATA,__data` at `0x6004`. Space accepts that form for this Foundation symbol only; it does not map address zero. The `alloc` and `init` calls at `0x2564` and `0x2574` use the connected class from `__OBJC,__cls_refs` at `0x8000` and the selector slots at `0x8044` and `0x8048`.

The matching Foundation class at `0x3886a86c` declares a 20-byte instance: `isa`, `_token` at +4, and three reserved pointers. Its `drain` and `release` both pass the token to `_NSPopAutoreleasePool`. Space uses an opaque guest frame address, checked against the current pool owner; it never follows a caller-supplied token. In the [SDK client](pool-sdk.m), the release prefix creates the outer pool. Compiled Objective-C sends observe an ordinary object's retain count `1 → 2 → 3`; inner `drain` takes it to `2`, and outer `release` to `1`. The client leaves four active pools at raw exit and succeeds again on relaunch (117). Replacing the inner token with the outer token faults (1); a nonzero relocation addend, a libobjc ordinal or a call stub naming the absolute dependency refuses entry (2). The client requires the iPhone SDK's Foundation headers, not its runtime library.

### Principal instance and fragile ivars, before UIApplicationMain

The pre-SDK [UIApplication header](https://github.com/NickThePowerful/iphone-dev/blob/f3ba993a2e2eb80bc51c84fee5bccdf209a60697/include/include/UIKit/UIApplication.h) declares `UIApplication : UIResponder` with a flags word and an orientation word. [UIResponder](https://github.com/NickThePowerful/iphone-dev/blob/f3ba993a2e2eb80bc51c84fee5bccdf209a60697/include/include/UIKit/UIResponder.h) inherits from `NSObject` with no additional ivars. The release agrees: `Sudoku` has a 28-byte instance, with `_window`, `_boardView`, `_nav`, and `alert` at offsets 12, 16, 20 and 24. These are byte offsets compiled into the instructions, not slots that can be moved during binding.

Selecting the release's UIKit install name (compatibility 1.0.0) **and** Foundation maps a separate [ARM UIKit class provider](../../services/darwin-armv6-uikit.c). Its method tables link to the actual Foundation metaclasses. It implements the end of the standalone responder chain, reading orientation, and setting/querying the interaction flag in instance storage; none of these methods acquires input. The loader accepts single-owner ObjC1 `__instance_vars` lists of up to 16 fields. It checks each field's alignment and extent against the parent, neighboring fields and the instance size. Object type annotations (`@` or `@"Class"`) neither instantiate nor bind the classes they name.

The [principal client](principal-client.c) executes in a **separate Mach-O**. It uses the release instructions through `0x25a3`: the earlier sends create the pool and obtain the class object, and the last two loads restore `argv` and `argc`. At `0x25a4` the fixture branches to its own observer, **not** `UIApplicationMain`. The observer checks all three arguments, allocates and initializes the subclass, checks `isa`, and writes distinct objects into its fields. The fixture attaches Sudoku's original four-entry ivar list and original `applicationWillTerminate` IMP. With the explicit `save` test argument, that IMP loads `_boardView` and sends `save` to it. Only that receiver, not its neighbors, records the call (exit 102). Without the argument the fixture exits 101 and no receiver saw `save`. This is a method test, not a board save, system quit event or proof that the release launched. A request to `run` faults. Missing framework dependencies and malformed, overlapping, unowned or shared ivar lists refuse entry.

**Run-loop boundary.** `--focused-work-surface` gives the visible work window
a focused seat; plain `--work-surface` never does. The private ARM adapter
`uikit_window_seat(window,0,NULL)` obtains a positive ticket. With the same
receiver and ticket it copies one 32-byte SPDP seat frame to checked guest
memory. `uikit_dispatch_one` calls an ARM callback only on delivery; zero
means idle, not quit. Hide, stale tickets, focus loss, and returning from
the activation revoke access. No privileged pointer enters the guest.

The [seat fixture](seat-client.c) runs the release's `0x2534..0x25a3`
instructions, then passes `argc`, `argv` and the principal class in r0–r2
to a fixture observer, **not** `UIApplicationMain`. QEMU PS/2 keys and motion
drive an Objective-C method on that principal's instance; `spaceSeatFrame:`
is a fixture selector, not historical UIKit. The frame is not a `GSEvent`.

**Foreground UIApplicationMain.** In Apple's [iPhone OS 1.0.2, build 1C28](https://ipsw.me/download/iPhone1,1/1C28), UIKit has the same install name and declared versions as Sudoku (229.0.0, compatibility 1.0.0). Its SHA-256 is `1f94e9c80a0c87a7237c27feb992d3dc2f29a5fb5e4fefa404a54e5725b6de2e`. At `0x323bc0dc..0x323bc114`, `UIApplicationMain` sends `alloc`, sends `_initWithArgc:argv:` with the original arguments, and stores the **initializer's result** in `UIApp`. `_runWithURL:` reaches `runWithURL:` and `performInitializationWithURL:`. The latter checks `respondsToSelector:`, opens a pool and, at `0x323b664c..0x323b6658`, passes the principal receiver and **nil** to `applicationDidFinishLaunching:`. Only the *suspended* branch constructs `UIApplicationDidFinishLaunchingSuspended`; it is not the foreground callback. The registered callback at `0x323baefc` sends `handleEvent:` to `UIApp`.

The [launch fixture](launch-client.c), not Sudoku, contains the unchanged `main` and executes its `bl 0x5db4` through the original UIKit stub. Its initializer returns a replacement instance. It checks the imported `UIApp` cell, nil argument and class, then presents its own key window. The event loop uses the [native WAIT operation](../../protocol/darwin-surface-loan.h); the guest consumes no instructions while idle. Only a delivered frame starts another bounded interpreter turn. The check observes QEMU's halted CPU before each PS/2 input. Foreground keyboard-downs use the borrowed record fields from 1C28 GraphicsServices’ `_GSCreateSyntheticKeyEvent` (`0x3098f630`). An overriding `handleEvent:` receives the real key, with a fresh autorelease pool per turn. Hover without contact generates no finger event. There is no default responder routing, retained CF event, touch delivery, general CF run loop, URL or suspended startup in this profile.

**Window-local pointer events.** Sudoku's `mouseDown:` passes the event in r1 and the address of its `CGPoint` result in r0 (`0x31f8..0x31fc`). The [ARM event adapter](pointer-event.h) uses the focused window's last SPDP ENTER or MOTION position for a left press or release; motion with the button held delivers a drag. SPDP already accounts for the window's physical origin. The adapter converts pixels to logical points once, and lends a distinct read-only event identity to the principal for the duration of `handleEvent:`. The getter rechecks the live focused loan and writes exactly two binary32 values to checked ARM memory. A key event is not a pointer event, and an old identity cannot be used in a later callback.

The [event client](event-client.c) uses the ordinary foreground loop. With a work window at logical `(0,28)`, a PS/2 press at physical screen `(977,509)` returns `(977,481)` in the window at 100%; drag and release at `(934,522)` return `(934,494)`. At 150%, the same inputs return `(651⅓,311⅓)` and `(622⅔,320)` to binary32 precision. The [QEMU gate](check-focused-input.py) also checks missing grants, nil and forged events, a prior event during the next callback, hiding the window, a short result buffer, a key and launcher focus loss. This fixture does not dispatch to a Sudoku view.

The foreground loop makes one routing decision on a left press. A press on the navigation bar stays with the bar through release, even if a drag cancels the button. A press in the board goes to the principal's `handleEvent:`; moving over the bar does not steal the drag or release. Hit testing and `GSEventGetLocationInWindow` use the very same window-local point. Leaving the work area cancels tracking without manufacturing a release. The [mixed navigation check](check-navigation.py) exercises both crossing directions on real PS/2 input.

Explicit `terminateWithSuccess` and `terminate` invoke `applicationWillTerminate` on the principal before C `exit(0)` or `exit(1)`, as in UIKit `0x323b71f8..0x323b7318`. The fixture checks the hook and registered `atexit` handler in order. Missing seat and launcher focus loss fail the activation without either callback. Neither focus loss nor bare `_exit` is a system quit request. No Apple framework bytes are packaged or executed.

### Standalone UIView geometry

The contemporary [UIView header](https://github.com/NickThePowerful/iphone-dev/blob/f3ba993a2e2eb80bc51c84fee5bccdf209a60697/include/include/UIKit/UIView.h) adds three object pointers, a `float`, an `int` and one word of flags after the inherited `isa`. There is no inline rectangle. The release confirms the 28-byte prefix: its 36-byte `ZBBoardView : UIView` places `controller` at 28 and `_previousHit` at 32. It calls the superclass `initWithFrame:` at `0x2e08` and its `bounds` override calls `objc_msgSendSuper_stret` at `0x37a8`. The [geometry declarations](https://github.com/NickThePowerful/iphone-dev/blob/f3ba993a2e2eb80bc51c84fee5bccdf209a60697/include/include/UIKit/UIView-Geometry.h) return `CGRect` for both `frame` and `bounds`.

Sudoku requires LayerKit 0.1.0 at ordinal 4 but imports no symbol from it. The [owner check and SDK gate](check-layerkit.py) reads the matching 1A543a UIKit and LayerKit. UIKit imports 44 LayerKit symbols, including `.objc_class_name_LKLayer` (absolute external zero). Its `UIWindow initWithContentRect:` uses `initWithFrame:`. `UIView _createLayerWithFrame:` asks the view class for `layerClass`, then allocates and initializes the layer and sets its delegate and bounds. `+[UIView layerClass]` sends `class` to `LKLayer`. These are static observations of Apple code, not instructions executed during a full Sudoku launch.

The [guest provider](../../services/darwin-armv6-layer.c) supplies the default 44-byte `LKLayer : NSObject`. Initializing a view's frame stores an owned layer at `UIView+4`; the layer's delegate at byte 32 does not retain the view. Position and size at bytes 8 and 16 describe the untransformed frame and zero-origin bounds. Releasing the view clears the delegate and drops its retain. The layer has no presentation, contents, transactions, animations or surface authority. The [SDK client](layer-sdk.c) changes its bounds and reads them through Sudoku's original `ZBBoardView bounds` IMP. Attempts to write the class or access work pixels without a loan fail. The gate also rejects the wrong dependency ordinal and incompatible LayerKit version. No Apple framework executable is mapped into the guest.

In the [separate view client](view-client.c), two instances with distinct fractional frames retain their own geometry and subclass fields. The [fixture](view-client.S) uses the original class pair, ivar list and `bounds` IMP; it attaches only that override, not Sudoku's controller-creating initializer. The client exits 103 after also checking that reusing one slot clears it without changing the other. Moving `controller` to byte 24 refuses entry; replacing the original super-send instruction with a trap faults.

### ZBCell layout and protocol inspection

The five release modules define four classes and **zero categories**. `ZBCell` and its metaclass both point to the adoption list at `0x8688`, whose one entry names the image-local `NSCoding` protocol at `0x86ac`. Its required instance descriptions at `0x8698` are `initWithCoder:` and `encodeWithCoder:`. Despite the section name `__cat_inst_meth`, these are [selector/type pairs, not IMPs](https://github.com/apple-oss-distributions/objc4/blob/d7f895253b88f5e6ac5d45cbaa830d8d9d10146d/runtime/runtime.h#L67-L80). The [historical runtime](https://github.com/apple-oss-distributions/objc4/blob/d7f895253b88f5e6ac5d45cbaa830d8d9d10146d/runtime/objc-runtime-old.m#L1781-L1809) separately sets the protocol object's `isa`, fixes its selectors and registers the protocol by name.

The loader validates one flat protocol owned by one local class/metaclass pair, with up to 16 distinct one-object-argument descriptions returning an object or void. The lists must account for their entire sections. Class methods sharing the adoption storage, inherited or extended protocols, and categories remain unsupported. On execution only, the loader connects the protocol's `isa` to libobjc's `Protocol : Object` (20 bytes), then seals the records and the activation-local registration slot read-only and non-executable. No guest IMP is taken from a protocol description.

The [SDK client](protocol-sdk.m) looks up the release's `NSCoding` through Foundation's `NSProtocolFromString`, checks its `name`, identity, [direct class conformance](https://github.com/apple-oss-distributions/objc4/blob/d7f895253b88f5e6ac5d45cbaa830d8d9d10146d/runtime/objc-class-old.m#L778-L795) and both selector/type pairs. Renaming the registered metadata changes which name resolves. There is no public `objc_getProtocol` extdef in this libobjc. The separate Foundation `NSNumber` receiver boxes signed 32-bit integers and binary32 values into guest `NSCFNumber` instances using `numberWithInt:` and `numberWithFloat:`. The client checks both value conversions and retain counts across pool drain; the four-byte `NSValue`/`NSNumber` public layout is unchanged. These are the numeric operations in the release cell's coding methods, not an implementation of `NSCoder` or archive persistence.

The [cell client](cell-client.c) runs [with and without the release adoption records](cell-client.S). Both exit 104 after reading `CGRect` at byte 4, checking the integer at 20 and byte at 24 on distinct receivers, and verifying that the byte store preserves adjacent padding. Neither test invokes a coder.

For an ivar pointing to `int` or `char`, any level of indirection occupies one aligned four-byte slot. Inspection never follows that pointer. In the **unchanged** image, `SudokuController.board` (`^^i`) passes the layout check and all class references resolve. Inspection does not bind or run the image.

### Attached content and navigation buttons

The separate [navigation client](navigation-client.S) executes the release's entire `-[Sudoku initApplication]` and its `CGRectMake` helper (`0x25dc..0x296b`). It substitutes a test principal and board. The original navigation and alert title descriptors bind to the ARM CoreFoundation class and answer `UTF8String`. It does not run Sudoku's controller initializer, board drawing or solver.

In [1C28 UIKit](https://ipsw.me/download/iPhone1,1/1C28), `setContentView:` at `0x323c3c70` replaces the first subview, sets its size to window bounds and its autoresizing mask to `0x12`. The ARM adapter retains attached children outside their fragile ivars and releases them on replacement or destruction. The [64-byte UINavigationBar](https://github.com/NickThePowerful/iphone-dev/blob/f3ba993a2e2eb80bc51c84fee5bccdf209a60697/include/include/UIKit/UINavigationBar.h) has an assigned delegate at byte 40. The title send at `0x2794` passes the two objects in r2/r3 and a stacked `BOOL` (`v20@0:4@8@12c16`). The framework's `_navBarButtonPressed:` at `0x323da438` sends the bar and signed index to the delegate: left 1, right 0. `enableAnimation` decrements a nonzero disable count; it does not initiate an animation.

The [guest adapter](../../services/darwin-armv6-navigation.inc) lays out both buttons, draws their actual caller-supplied printable titles over window-local root content, and hit-tests surface-local SPDP coordinates at output scale. It uses Space's existing mono strike and work backing, not a stock UIKit skin or another window. No new native trap, grant or input reader is involved. This profile supports wholly contained, integral, untransformed views, full-window root drawing, up to 23 printable ASCII bytes per title, styles 0/3 and `leftBack:NO`. It does not implement a navigation stack, animated transitions, general responder or touch routing, or UIKit button objects. The [QEMU check](check-navigation.py) tests titles, changed widths, pressed pixels, cancellation, both real delegate sends and teardown at 100% and 150%. Without a seat the bar can paint but cannot receive a click.

### UIHardware before window creation

The [pre-SDK UIHardware header](https://github.com/NickThePowerful/iphone-dev/blob/f3ba993a2e2eb80bc51c84fee5bccdf209a60697/include/include/UIKit/UIHardware.h#L17-L28) declares `+[UIHardware fullScreenApplicationContentRect]` separately from `mainScreenSize`. Space interprets application content as the active output's usable logical work area. Reading it requires the shell's [display metadata opt-in](../../docs/compositor-client-split.md#display-metadata-before-a-window-exists), not a surface or input seat. Denial stops the call; the CGRect ABI has no errno result.

The [separate ARM client](work-area-client.S) executes Sudoku's original `0x25dc..0x262f` instructions, literals and stret stub, stopping before it sends `alloc` to `UIWindow`. The caller passes the result address in r0, the class in r1 and the selector in r2. The client checks both canaries around four binary32 values: `(0,28,1920,1024)` at 100% (exit 105), and `(0,28,1280,664)` on the same output at 150% (exit 106). A result that straddles the ARM stack boundary faults. In the release, the caller zeros only its first rectangle's origin, then sends the query again at `0x2674` and passes that full rectangle to `initWithContentRect:`. The fixture does not execute the second send or create the window.

### UIWindow construction and presentation

The [pre-SDK UIWindow](https://github.com/NickThePowerful/iphone-dev/blob/f3ba993a2e2eb80bc51c84fee5bccdf209a60697/include/include/UIKit/UIWindow.h) inherits the 28-byte `UIView` prefix and adds nine four-byte slots (including level and flags). `initWithContentRect:` accepts four binary32 values; the release passes x/y in r2/r3 and width/height at sp/sp+4. The [window fixture](window-client.S) executes the unmodified `0x25dc..0x26a3` instructions, including the second UIHardware send, initializer and store to receiver+12. Its receiver is fixture storage, not a running Sudoku application. The [observer](window-client.c) reads `frame` and zero-origin `bounds` before release: exit 107 at 100%, 108 at 150%. No presentation authority is required for construction.

The release next calls `orderFront:self` at `0x26bc`, `makeKey:self` at `0x26d8` and `_setHidden:NO` at `0x26f4`. The fixture executes those original instructions against the constructed window. Trying to order the full work rectangle front is denied even with `--display-info --surface`: it does not fit the [bounded loan](../../docs/compositor-client-split.md#cpl3-darwin-loans-bounded-pixels-or-a-focused-modal). A separate 64×16 window with `--surface` executes all three sends, then hides, shows again and releases (exit 109). A different receiver cannot hide it; a hidden or unattached receiver cannot become key. A seat, event loop, GSWindow, LayerKit rendering and Sudoku pixels are not implemented by these methods.

`work-window.macho` is the `DIRECT_WINDOW` build of the same fixture. It executes
all 284 consecutive bytes from the release's `0x25dc..0x26f7` unchanged before
the observer runs. With `--display-info --work-surface` the original sequence
can present its actual rectangle. At 1920×1080/100% the logical and physical
rectangles are `(0,28,1920,1024)`. At 1280×720/150% the logical rectangle
`(0,28,853,424)` becomes physical `(0,42,1280,636)`. The observer then writes
five colored marks to its Space loan; these are fixture pixels, not Sudoku.
After `check-objc1.py`, run `python3 fixtures/arm1176-runner/check-work-scanout.py
BUILD/work-window.bin TRANSLATOR OUT` to check the marked, hidden, re-shown,
fresh-receiver and released frames on both actual QEMU outputs.

### The first fill in ZBBoardView.drawRect:

`UICurrentContext()` returns an opaque 32-bit handle for the activation's visible
work window, or zero without one. Neither display metadata nor a visible 64×16
loan supplies this context. Hide or release invalidates the handle. Re-show
preserves pixels, but supplies a fresh context with default opaque black fill.
There is one window-local, top-left coordinate system, not a view hierarchy or
a stack of contexts. The adapter recognizes the existing output half-step scales
(50–200%) by matching both logical and outward-rounded backing extents.

`CGContextSetFillColor` reads four binary32 DeviceRGB components (R,G,B,A)
through the bounded ARM bus. `CGContextFillRect` takes context in r0, x/y/width
in r1/r2/r3, and height at the **user** stack pointer. It clips to logical and
physical bounds and blends by alpha and pixel coverage into XRGB backing. This
changes owned pixels only: presentation still requires the existing SPDP commit.
Nonfinite operands, short reads, and stale or wrong handles cannot draw.

The [fixture](fill-client.S) executes the release's 256 unchanged bytes at
`[0x2ec4,0x2fc4)`, including its three calls at `0x2f78`, `0x2fa4` and
`0x2fc0`. Its original constants specify opaque white; the [caller](fill-client.c)
supplies the rectangle and stand-in receiver with a nil controller. This is not
Sudoku running; this fill-only fixture returns before the path loop.
After `check-objc1.py`, run `python3 fixtures/arm1176-runner/check-work-scanout.py
BUILD/fill.bin TRANSLATOR OUT --fill` to compare the whole framebuffer at 100%
and 150%, including independently supplied colors and rectangles and cleanup.

### The grid loop in ZBBoardView.drawRect:

`CGContextBeginPath`, `MoveToPoint`, `AddLineToPoint`, `ClosePath`, `SetLineWidth`
and `DrawPath` operate on the same live drawing context. This profile accepts
one straight segment with optional close and mode 3 (`kCGPathFillStroke`). A
segment encloses no area. Its butt-capped stroke uses the default opaque black,
independent of fill color; retracing it on close does not blend it twice.
Begin discards the current path. Draw consumes it without resetting the width.
Each fresh context starts with no path and width one. The adapter accepts
finite coordinates in ±32768 points and positive widths up to 4096 points.
It refuses extra segments and unsupported modes. Axis-aligned edges use exact
pixel coverage and diagonals use 4×4 subpixel sampling, clipped to the loan.

The `GRID` build of [fill-client.S](fill-client.S) copies `[0x2ec4,0x31bc)`
from the SHA-256-checked release: the complete compiled method, including its
return and literal pool. Its fixture caller supplies a 90×138-point rectangle
within the existing instruction budget and a nil controller. The method sends
`cells` and `count` to nil, fills white, then draws 90 horizontal/vertical pairs;
the loop condition really is `i < rect.size.width`, not `i < 10`. Only ten
pairs intersect the white board. The fixture presents via the existing SPDP
commit. These are original grid instructions, not an application launch or
rendered cell contents. No puzzle, navigation bar or UIKit callback is supplied.

After `check-objc1.py`, run `check-work-scanout.py` with `BUILD/grid.bin`, the
translator, a capture directory and `--grid`. Repeat with a different directory
and `--line` for the reversed, clipped diagonal, independent fill color, zero
length, repeated close/draw and discarded path. Each invocation compares the
entire real QEMU scanout at 100% and 150%, including hide, restore and release.

### The graphics state around renderCell: text

`CGContextSaveGState` copies the mutable graphics attributes supported here:
DeviceRGB fill and alpha, logical line width, font face, and font size. `CGContextRestoreGState`
pops one snapshot. Each live context has eight slots; an unbalanced restore
or ninth save stops the ARM process. A new context has an empty stack. No
snapshot holds pixels, a loan handle, or the current path. The six-component
text matrix likewise belongs to the context, not the graphics state. See the
[Quartz CGContext reference](https://leopard-adc.pepas.com/documentation/GraphicsImaging/Reference/CGContext/index.html#//apple_ref/c/func/CGContextSetTextMatrix).

The [state client](gstate-client.c) executes `renderCell:`'s save, matrix
argument setup and restore fragments at `[0x34c0,0x34c8)`, `[0x3518,0x3544)`
and `[0x3574,0x357c)` in a separate image. At 100% and 150% it checks nested
restores against colors and stroke widths in the guest's actual backing. A
pending path survives restore; a consumed one does not reappear. The ARM
matrix getter returns all six floats through a checked struct-result buffer,
unchanged by both pops.

### Counted text in the live work surface

`CGContextSelectFont` maps `Arial` to Space UI Sans and `Courier` to Space Term Mono.
The two Space family names also select their faces directly. The build exports the
95 printable ASCII glyphs and advances from each [licensed strike](../../components/font.in).
Both share an eight-unit em and a seven-unit baseline. The profile accepts MacRoman
encoding, sizes greater than zero through 128 points, and names up to 31 bytes.
An uncovered byte uses the display-text fallback box. No host font lookup occurs.

`CGContextShowTextAtPoint` takes a counted array, not a C string. It checks the
live work handle, the ARM stack length argument, and the complete input span before
painting. Runs are limited to 256 bytes. The supplied user-space baseline replaces
the text matrix translation. The linear part transforms both the glyphs and their
advances; the final pen position remains in the matrix even after a graphics-state
restore. The renderer accepts axis-aligned scales and reflections up to 4× and
origins within ±32768 points. It refuses shear and rotation rather than ignoring them.
The work surface supplies the physical scale and clip. Glyph coverage uses 4×4
sampling and the same fill-color source-over operation as rectangle fills.

The [text client](text-client.c) supplies four cell records and a collection to
the release's complete `drawRect:`. Its `renderCell:` send dispatches to the
original code at `0x337c`, including the three cell getters and local affine
constructor. Mode `P` supplies 1, 7, 0, 9. Mode `V` changes only those values to
8, 2, 4, 0. A zero leaves its cell blank. The second cell is not editable and
draws at half opacity. The client supplies an 81×192-point dirty rectangle,
not a puzzle generator or UIKit redraw callback. The interpreter budget stays unchanged.

After `check-objc1.py`, run `check-work-scanout.py BUILD/text.bin TRANSLATOR OUT --board`.
Use `--board-values` and `--text` with separate output directories for the changed
cells and the general text client. The tests compare the full scanout at 100% and
150%. The text client checks proportional and fixed advances, an embedded NUL,
restored face and size, a reflected glyph, and clipping at the work edges.

### Mach initialization: activation rights and page geometry

Sudoku reads the libSystem data slot at `0x60f4`, then reads the function pointer it names. If non-null it calls that function at `0x2408`. In [Apple Libc-391.5.22](https://github.com/apple-oss-distributions/Libc/blob/33cf694a25b02c895c450328ba8294c8200ef077/mach/mach_init.c#L219-L246), `mach_init_routine` points to `mach_init`, which runs once even if both the constructor and CRT call it. It [obtains task and host rights, initializes MIG and sets page geometry](https://github.com/apple-oss-distributions/Libc/blob/33cf694a25b02c895c450328ba8294c8200ef077/mach/mach_init.c#L107-L167). `mig_init(0)` [allocates the default reply port](https://github.com/apple-oss-distributions/Libc/blob/33cf694a25b02c895c450328ba8294c8200ef077/threads/mig_support.c#L57-L69); [bootstrap lookup](https://github.com/apple-oss-distributions/Libc/blob/33cf694a25b02c895c450328ba8294c8200ef077/mach/mach_init_ports.c#L73-L96) requires the task right. In [XNU-1228.0.2](https://github.com/apple-oss-distributions/xnu/blob/2ee652fd67a310799da1581a85d9d5c3bd0978d2/libsyscall/mach/mach_init_libSystem.c#L36-L54), libSystem's constructor does the initialization and the legacy function pointer remains for compatibility. Neither source identifies the exact implementation in Sudoku's ARM libSystem 94.0.0. An empty compatibility call without the earlier initialization would not be equivalent.

The ARM provider supplies `vm_page_size`, `vm_page_mask` and `vm_page_shift` as per-activation 32-bit data. They describe the **guest** geometry used by the loader and stack, not the x86 host. The [ARM `host_page_size`](host-page-size.c) implements the [local, non-RPC query](https://github.com/apple-oss-distributions/xnu/blob/2ee652fd67a310799da1581a85d9d5c3bd0978d2/libsyscall/mach/mach_init.c#L88-L93); it conveys no host right. The [compiled SDK client](mach-page-client.c) rounds a pointer using the reported size, writes the last byte of a mapped page and faults at the next page. Modifying its public size cache does not alter the query or a fresh activation. An RX output pointer is denied.

For an image importing Mach rights without the Mach initializer, the translator acquires this linked process's task send right and one default reply receive right before ARM entry. With the initializer, the callback itself acquires them. The task cache is the 32-bit `mach_task_self_` data object. Without a thread identity, `mig_get_reply_port()` uses the [task fallback](https://github.com/apple-oss-distributions/Libc/blob/33cf694a25b02c895c450328ba8294c8200ef077/threads/mig_support.c#L87-L107). The [ARM veneers](mach-ports.S) for task/host self and new reply rights execute `svc #0x80` with a negative Mach trap number in r12. Compare Apple's [published A32 calling convention](https://github.com/apple-oss-distributions/xnu/blob/76e12aa3ea3036173a61fa1081c3be890e626e79/osfmk/mach/arm/syscall_sw.h). Only the known veneer sites dispatch. ARM guest addresses never become x86 syscall arguments.

`pid_for_task` copies out the linked process's PID. The [ARM MIG client routines](mach-rpc.c) use the current receive right for `_host_page_size` (RPC 202, distinct from the local `host_page_size`) and `mach_port_deallocate` (3206). The translator bounds both message copies and narrows the x86_64 page size to an ARM32 word. The linked personality enforces destination, receive right, and send-reference counts. Mutating the public task cache cannot turn a reply port into a task port. The [SDK client](mach-rights-client.c) checks these effects, output canaries, RX pointer denial and fresh capacity after exhaustion. On a kernel without the linked traps, startup refuses rather than caching BSD `ENOSYS` as a port name.

The first port query in 1A543a `_mach_init_ports` is `task_get_special_port(task, TASK_BOOTSTRAP_PORT, &bootstrap_port)` at `0x3007de70..74`. The matching ARM library's getter (`0x30005204`) sends MIG 3409, a 36-byte request with selector 4; the result is a single port descriptor. The setter (`0x300288f4`, **not** a startup call) sends MIG 3410 with one `COPY_SEND` descriptor in a 52-byte request. Historical [XNU special-port handling](https://github.com/apple-oss-distributions/xnu/blob/432bdb7e36a0700d0c7651880b5a06c686653b33/osfmk/kern/ipc_tt.c#L783-L909) copies the installed right on get; a valid empty slot yields `KERN_SUCCESS` and `MACH_PORT_NULL`.

The [ARM adapter](mach-special.h) implements those two envelopes for one activation. The linked `mach_port_type` RPC checks the task destination, reply receive right and installed send name. Only the three existing activation-lifetime objects (task, host, main thread) can be installed. The slot records the object independently of the guest's last name; a get takes a new send reference via its actual issuer. Task and host slots are readable, not replaceable. Nothing installs a bootstrap service at launch. The SDK client deliberately installs its **host object**, retires the host name, retrieves a fresh send right, clears the slot and still queries the page size through that copy. It tests stale and receive-only input, loss of task authority, RX output denial and an empty slot on relaunch. No general descriptor transport or cross-task lookup is provided.

The next 1A543a call takes a host send right and passes clock ID 0 to `host_get_clock_service` (`0x3007de80..88`). The [host](https://github.com/apple-oss-distributions/xnu/blob/432bdb7e36a0700d0c7651880b5a06c686653b33/osfmk/mach/mach_host.defs) and [clock](https://github.com/apple-oss-distributions/xnu/blob/432bdb7e36a0700d0c7651880b5a06c686653b33/osfmk/mach/clock.defs) protocols and SDK message layouts define RPCs 206 and 1000. With a live host send right, reply receive right and the realm's timer grant, 206 returns a **distinct clock send right**. RPC 1000 on that right returns two 32-bit words: seconds and nanoseconds of Space uptime from a single 100 Hz PIT tick sample. It is not RTC/calendar time. No alarm, control interface or additional thread is created. The existing bootstrap-slot setter still accepts only task, host and main-thread objects.

The [SDK clock client](mach-clock-client.c) checks send type, repeated acquisition, last-drop invalidation, wrong destination, calendar refusal and RX output denial. It leaves a live name for the next launch to reject. The harness brackets both samples with independent Space shell `ticks` readings; PIT IRQs advance between samples **without another guest syscall**. Pass `--no-timer-kernel` to `check-mach-rights.py` with a control kernel omitting `cap-timer()` from `run-supervisor`'s realm grants: the same getter returns `KERN_NO_ACCESS` without writing its output.

In release-matching 1A543a, `_mach_init_routine` at `0x380025a0` points to Thumb `_mach_init` (`0x3007f679`). `_mach_init_doit` installs the post-fork callback, sets early thread identity, creates the MIG reply right and asks the host for page geometry. It calls `_mach_init_ports` at `0x3007f61a`. A successful lookup of a **null** bootstrap port still proceeds to clock lookup, `semaphore_create(task,&clock_sem,0,0)` at `0x3007de9a`, host drop and recycle receive allocation at `0x3007deb2`. Next are `mach_ports_lookup` and, on success, `vm_deallocate` of the returned array. The final fixed `vm_map` at `0x3007f63c` is best effort: the ARM loader has already reserved `__PAGEZERO` with no permissions.

Space executes a [guest ARM implementation](mach-rpc.c) of this ordinary, once-only initializer. Its temporary unsigned pthread record in r9 has TSD[0] at `+0x48` and a cthread-layout reply at `+12`, distinct from the task fallback. The later pthread hook installs the signed main record and its own reply at `+0x250`. At `0x30079824` the **matching** `_other_libc_init` calls only `___xlocale_init`, not `__guard_setup` as in the desktop Libc source. At `0x300958c4` the ARM library allocates a TSD key with a null destructor if `___locale_key` is still -1. Its first allocatable key is 4 (`___pthread_tsd_first` at `0x38003f40`), with a 128-slot ceiling. The guest supports this key lifecycle through activation exit; there is no key-destructor dispatcher, fork system call or child launch.

MIG 3418 creates a FIFO counting semaphore in the linked task's two-slot object pool; 3419 destroys it using a `MOVE_SEND` descriptor. Signal and immediate acquisition change that object's count. An empty zero-duration timed wait expires; waiting for another thread is explicitly unsupported. Space's channel wait queue parks kernel tasks, not the sole interpreted ARM main thread. Dropping the last send name is **not** destruction; task teardown also reclaims unnamed objects. The [SDK client](mach-sem-client.c) tests those distinctions, refusal with the wrong task, count overflow, exhaustion and stale names on relaunch.

The ARM address-space adapter retains up to three task/host/main-thread objects in the task's registered slots. Lookup copies send references into one separately owned RW/NX out-of-line guest page; deallocation unmaps it, not its names. The [startup client](mach-start-client.c) verifies those operations and the null-page denial, reads time and signals/waits on the callback's actual ports, and checks that a second call does not reset pthread/TSD state. `check-mach-rights.py --legacy-crt …` runs both original CRT calls in order as well as an intermediate observer. Removing the timer grant stops the callback before the observer. This is not a general VM interface, Mach transport, multi-waiter semaphore, or dyld implementation.

### ARM32 default rune locale

Sudoku's `-[SudokuController load:]` loads an unsigned byte and calls its local `___isctype` with the digit mask `0x400` at `0x4938`. For indices 0–255 the helper loads the non-lazy pointer at `0x60f8` (`0x4a24 + 0x16d4`) and tests the word at `base + 0x34 + 4*index` (`0x4a1c..0x4a2c`). It does not call a ctype function in libSystem. This is disassembly, not a claim that the release reached the call.

Apple's [Libc-391.5.22 header](https://github.com/apple-oss-distributions/Libc/blob/33cf694a25b02c895c450328ba8294c8200ef077/include/runetype.h#L94-L122) and [default table](https://github.com/apple-oss-distributions/Libc/blob/33cf694a25b02c895c450328ba8294c8200ef077/locale/FreeBSD/table.c#L48-L250) give `RuneMagi`, encoding `NONE`, two null 32-bit callbacks at 40 and 44, and invalid rune `0xfffd` at 48. The three 256-word arrays start at 52, 1076 and 2100. Three empty 8-byte ranges, a null variable and its zero length complete the object at 3156 bytes. There is no charclass tail. Compiling the historical initializer for `armv6-apple-ios2.0` gives SHA-256 `26bb20f901742ddba9f0d455015bd56a931e4fa61bb2cddaf2da15ec3c059c89`; all 3072 array bytes match the [shared table source](../../services/darwin-rune-locale.asm). The LP64 `RuneMagA` header and page padding are not shared.

With `--iphone-sdk`, `check-arm1176-macho.py` boots an [SDK-typed client](rune-client.c) that checks the legacy fields and every cached word. Its non-lazy import and `ARM_RELOC_VANILLA` reference to byte 3155 identify the same object. A read at byte 3156, a write and a fetch are denied. A one-past relocation, lazy data binding or libobjc ordinal refuses entry. This is a read-only default table, not mutable locale selection.

### Early ARM main pthread

Sudoku's four non-lazy libSystem slots are `0x60ec` (`__cthread_init_routine`), `0x60f0` (`_errno`), `0x60f4` (`_mach_init_routine`) and `0x60f8` (`__DefaultRuneLocale`). Binding order is not call order. The [toolchain CRT](https://github.com/NickThePowerful/iphone-dev/blob/f3ba993a2e2eb80bc51c84fee5bccdf209a60697/csu/crt.c#L164-L180) calls the Mach hook first. At `0x240c` the release loads the address of the cthread import slot from `0x24bc`, reads the address of the provider variable, then reads its value. A zero value skips the call; a nonzero value is called at `0x242c`. Neither case permits an unresolved **address of the variable**. Next are keymgr at `0x2430`, dyld initializer and terminator lookups, then a zero store to `errno` at `0x2474`.

Apple [Libc-391.5.22](https://github.com/apple-oss-distributions/Libc/blob/33cf694a25b02c895c450328ba8294c8200ef077/pthreads/pthread.c#L1282-L1294) installs the initial pthread as self, records its stack and Mach thread right, and [exports `pthread_init` in the hook cell](https://github.com/apple-oss-distributions/Libc/blob/33cf694a25b02c895c450328ba8294c8200ef077/pthreads/pthread.c#L1335-L1346). MIG [distinguishes that thread's reply right from the task fallback](https://github.com/apple-oss-distributions/Libc/blob/33cf694a25b02c895c450328ba8294c8200ef077/threads/mig_support.c#L89-L105). [Libc-498](https://github.com/apple-oss-distributions/Libc/blob/75cf8fc6e4c13435ee1ab7900b4e1c8b165f9e28/pthreads/pthread.c#L1900-L1919) instead exports a non-null compatibility callback that does nothing. In that generation, the [libSystem constructor](https://github.com/apple-oss-distributions/xnu/blob/2ee652fd67a310799da1581a85d9d5c3bd0978d2/libsyscall/mach/mach_init_libSystem.c#L31-L47) calls the [real `pthread_init`](https://github.com/apple-oss-distributions/Libc/blob/75cf8fc6e4c13435ee1ab7900b4e1c8b165f9e28/pthreads/pthread.c#L1851-L1869) before CRT entry. These are historical implementations, not identification of the ARM libSystem 94.0.0 named in the release. Neither supports manufacturing a null cell or returning success on an uninitialized thread.

**Release-matching library.** The [Apple iPhone OS 1.0 restore archive](https://ipsw.me/download/iPhone1,1/1A543a) contains ARM `libSystem.B.dylib` in `694-5259-38.dmg` (dylib SHA-256 `6243ad0b202fa364ac7b243f0416013f81416e32abb3c69e30c6b020250448e2`). Its `LC_ID_DYLIB` matches Sudoku's load command: install name, current version **94.0.0**, compatibility **1.0.0**, timestamp **1180124525**. The data cell at `0x38002540` points to Thumb `_pthread_init` (`0x3007c9bd`), not a null or compatibility callback. At `0x3007ca4e..96` it installs self in TSD[0], calls the register setter, obtains `mach_thread_self()` and marks the initial thread as parent. `pthread_self` reads r9 (`0x300017f0`); `pthread_getspecific` reads `[r9 + 0x48 + 4*key]`. The stack accessors (`0x3002c8d0..de`) read offsets `0x248` and `0x24c`; MIG (`0x300052f2..5334`) reads and fills `+0x250`. This is **128** TSD slots, not the 768 in later Libc.

**Corroboration only.** The [iPhone OS 1.0.2 restore library, build 1C28](https://ipsw.me/download/iPhone1,1/1C28) has the same install name and versions and the same routines and offsets, but timestamp **1184307856**, SHA-256 `d60f5ba4b2c8c7bebe0ff35df2c3ee9018ca38972cef3b70eb0e1e9f2334bcca`. The [Libc-391 layout](https://github.com/apple-oss-distributions/Libc/blob/33cf694a25b02c895c450328ba8294c8200ef077/pthreads/pthread_internals.h#L82-L136) also agrees. No Apple library or instructions from it are packaged.

Space's writable hook cell contains an RX guest callback. It installs the [record](main-pthread.h) in r9 and TSD[0], with the actual 4 KiB stack and one trap-27 send reference. The linked kernel owns the rights; no thread is created. The first post-init MIG request allocates a distinct receive right within the existing four-slot limit. Exhaustion returns null, not the task fallback. Relaunch discards the record and rights. This profile has no additional pthreads, general TSD-key API, scheduler controls, MIG port destruction, libc constructor or dyld startup. Accessor-only images without the early hook are refused rather than run uninitialized.

With `--legacy-crt`, [check-mach-rights.py](check-mach-rights.py) executes public CRT offsets `0x44..0x11f`, byte-identical to Sudoku `0x2354..0x242f`. Test-owned cthread controls skip a null cell (80), call a counting callback once (81), or fault fetching RW data (1). For the isolated cthread import, a test-owned Mach cell samples the task fallback before the CRT calls the bound initializer. The [SDK client](pthread-client.c) then checks r9, private fields, public accessors, real right types, refcounts after a second init, cache reuse and remaining capacity (91); an exhausted cache returns null (92). A forged handle faults and the pthread record cannot execute. These programs stop before keymgr. The focused surface grant does not change the release's binding result.

### Process termination

Darwin prefixes C link names with an underscore. `_atexit` registers a guest function; `_exit` is C `exit`, which calls the registered functions newest first; `__exit` is C `_exit`, which skips them. The [guest ARM implementation](termination.c) keeps up to 32 pointers in a fresh RW/NX mapping per activation. Registration returns zero or, if full, `-1` with `errno == ENOMEM` and the pending list unchanged. Normal exit pops each pointer before calling it, so a newly registered handler runs next. If all handlers return, the original status reaches the existing exit syscall veneer. There is no host callback, stdio flush implementation, C++ finalizer or dyld unload operation in this profile.

The [historical CRT](https://github.com/NickThePowerful/iphone-dev/blob/f3ba993a2e2eb80bc51c84fee5bccdf209a60697/csu/crt.c#L216-L230) registers a non-null dyld module terminator and calls `exit(main(...))`. Sudoku's call to `atexit` is conditional at `0x2464`; the call to `main` at `0x2488` is followed by `exit` at `0x248c`. A raw `LC_UNIXTHREAD` entry is not `main`; its return address is not synthesized into `exit`.

The [test CRT](termination-client.S) calls a [compiled main and handlers](termination-client.c). In separate A32 and Thumb binaries, a guest handler registers another handler while draining the list. Guest memory records the order `2,3,1`; the final handler observes it and calls `_exit`, yielding 231 on main return and 232 on explicit exit. Other paths let every handler return (statuses 41 and 58), or call `_exit` directly (73). A fresh launch can register 32 handlers even immediately after a raw exit discarded 32 pending ones. A 33rd registration fails without disturbing the first 32. Calling a handler in writable guest data is denied by the ordinary instruction-fetch check.

### Live-image registration

The [iPhone toolchain CRT](https://github.com/NickThePowerful/iphone-dev/blob/f3ba993a2e2eb80bc51c84fee5bccdf209a60697/csu/crt.c#L173-L203) calls keymgr without passing a section or address. In Sudoku the call is at `0x2430`; the preceding 220 bytes of `__start` match the toolchain's `crt1.o`. [Apple keymgr-16](https://github.com/apple-oss-distributions/keymgr/blob/7b8a7785f48f807de6195e1f04ccfb64caeda09b/keymgr.c#L765-L771) installs dyld hooks from the exported function. [Keymgr-18](https://github.com/apple-oss-distributions/keymgr/blob/adea87d26a31162bbf92dba8b94c4bef1b0c3815/keymgr.c#L780-L794) installs them from libSystem initialization and keeps the export for compatibility. Neither identifies which code shipped in ARM libSystem 94.0.0.

Space implements the observable case of **one main executable at its preferred address**. When the client needs these APIs, the runner maps the validated Mach header and load commands read-only, plus a read-only dyld entry containing the header address and zero slide. The [guest ARM provider](live-images.c) registers the image before the program's entry. Its writable key 301 holds the 40-byte GCC3 live-image record. Repeated registration preserves the record, including fields modified by the consumer. The provider's ARM code and key table live inside the translator process; process teardown discards both on exit or denial. There is no global registry to clean up in the kernel.

The [compiled client](live-client.c) locks key 301 before the explicit compatibility call, checks the Mach header against dyld's public lookup, modifies the record, and checks its identity after two calls. Registering an add hook invokes actual guest code for the resident image. `getsectdatafromheader` returns the original section extent, not a fabricated unwind record. One fixture checks an actual `__TEXT,__eh_frame` CIE and FDE covering that callback; the other checks a null pointer and zero size when the section is absent. The fixtures exit 91 and 61 respectively, or 92 and 62 with another argument. Writing to or executing the header is denied.

Only the main image is enumerable; veneers are not Mach-O dylibs. There is no `dlopen`, `dlclose`, live image removal, or remove-hook import. Process exit is not a dyld unload notification. The supported key APIs are single-threaded, with 16 bounded entries, not pthread locks or a general exception runtime. Neither this lookup nor the Sudoku import proves exception unwinding or UIKit startup.

## Reproduce

With a checkout of S5LBox containing the pinned revision, Clang/LLD 19, a local macOS 10.12 SDK, the source-built Inauguration compiler, and the original iPhone Sudoku 1.0.2 executable:

```sh
out=$PWD/.amp/in/orb-backup/arm1176
bash fixtures/arm1176-runner/build.sh "$S5LBOX_DIR" "$MACOS_SDK" "$out"
bash scripts/select-kernel.sh "$out"
source scripts/darwin-providers.sh
build_darwin_providers "$out"
python3 scripts/check-arm1176-sudoku.py --runner "$out/runner.macho" --kernel "$out/kernel.bin" \
  --libsystem "$out/libsystem.bin" --sudoku "$SUDOKU_APP/Sudoku" --msg-send "$out/msg-send.bin" --build-dir "$out/check"
python3 scripts/check-arm1176-macho.py --runner "$out/runner.macho" --translator "$out/arm1176-v1.translator" \
  --kernel "$out/kernel.bin" --libsystem "$out/libsystem.bin" --sudoku "$SUDOKU_APP/Sudoku" --build-dir "$out/dynamic"
python3 fixtures/arm1176-runner/check-mach-rights.py --iphone-sdk "$IPHONE_SDK" --legacy-crt "$CRT1_O" \
  --translator "$out/arm1176-v1.translator" --kernel "$out/kernel.bin" --libsystem "$out/libsystem.bin" --build-dir "$out/rights"
python3 fixtures/arm1176-runner/check-objc1.py --iphone-sdk "$IPHONE_SDK" --sudoku "$SUDOKU_APP/Sudoku" \
  --runner "$out/runner.macho" --translator "$out/arm1176-v1.translator" --kernel "$out/kernel.bin" \
  --libsystem "$out/libsystem.bin" --build-dir "$out/objc1"
```

Pass `--iphone-sdk "$IPHONE_SDK"` to `check-arm1176-macho.py` to compile the termination clients against the SDK's `stdlib.h` and `unistd.h` (verified with iPhoneOS 9.3 headers and an ARMv6 iOS 2.0 target). Without that option the same functions use freestanding declarations. No Apple runtime is linked into the translator. Neither the original app nor a snapshot of its code or data is redistributed here.
