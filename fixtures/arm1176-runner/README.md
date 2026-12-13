# Running an upstream ARM core inside Space

This probe builds [S5LBox's MIT-licensed ARM1176 interpreter](https://github.com/j0shua-SYSON/S5LBox/tree/e2da92f6c8a97bf5a2dec72fc3378e46fc721fc5/core/src/arm) into an x86_64 user executable. QEMU boots **x86_64 Space**; Space's existing linked Mach-O loader runs the probe at CPL3. ARM instructions are interpreted by S5LBox inside that process, not by a host-side ARM emulator. The SDK supplies headers and link stubs at build time, not a runtime or an Apple kernel. The builder writes the upstream license beside the executable; keep them together.

`runner.macho <guest-file>` reads a call vector from the guest filesystem. Its header is seven little-endian 32-bit words: region count, entry address (low bit selects Thumb), initial r0, r1, r2, instruction budget and aligned result offset in data. Next comes one 4 KiB page of input data, then the regions. Each region has three 32-bit words (guest address, byte count, permissions: 1 for read, 5 for read/execute) followed by its bytes. They must not overlap. Returning to `0xffff0000` prints r0 and the selected data word.

Only executable regions can be fetched. The data page at `0x100000` and stack at `0x200000` are writable, not executable. Each vector starts in ARM user mode and allows at most 16,384 steps. A translated process gets 32,768 steps, or 1,048,576 if it maps UIKit, including initialization. Only delivery of a focused input frame renews the turn. A nonreturning turn exits with `ARM budget exhausted`. A denied memory access ends the process; an exception or change out of user mode ends execution before another instruction. The CPU does not install exception handlers, emulate devices or resolve imports.

The pinned core's VFP11 unit runs on the existing x86_64 guest CPU, with fresh registers at ARM entry. Loads and stores use the same checked bus as integer instructions. The [Sudoku gate](../../scripts/check-arm1176-sudoku.py) executes the original cell-size calculation from `-[ZBBoardView drawRect:]` (`0x2f04..0x2f2b`), including PC-relative literals. A 157.5 by 250.5 frame gives 17.5 by 22.5 cells. Changing the guest rounding mode gives adjacent binary32 results for 1/9. An out-of-range store and a user write to FPEXC still fail. These vectors do not invoke UIKit or draw a board.

For Objective-C calls the vector harness supplies a cell and binds the release's `_objc_msgSend` lazy pointer to a [guest ARM routine](../../services/darwin-armv6-msgsend.S). The CPU executes the release stub and the routine as ordinary ARM code. For the cell vectors, the routine compares selector names in the original instance method list and tail-calls the matching implementation with the original arguments. These vectors use unconnected records: they do not follow on-disk superclass names. They do not invoke the app's entry point or simulate a UI event.

## Ordinary launch

The builder also produces `arm1176-v1.translator` for boot record 45. Its eight-byte `SPARMv1\0` header frames an x86_64 Mach-O. Record 20 holds the ARM executable selected for `darwinrun`, not the translator or a vector. This build reads only record 20 through the activation-scoped copy trap; it never opens an argument as a pathname. It marshals the shell arguments, empty environment and selected `executable_path=` string into a 32-bit guest stack.

The [loader](../../services/darwin-armv6-macho.c) recognizes preferred-address, little-endian ARMv6 Mach-O with an A32 `LC_UNIXTHREAD` entry. It reads each undefined symbol's library ordinal. The runner resolves the **install name and symbol together**, including for lazy/non-lazy pointer slots and external, non-PC-relative long `ARM_RELOC_VANILLA` fixups. It writes guest addresses only to validated writable targets. External data references retain their in-place addend, which must stay inside the exported object. Unresolved references stop launch before entry; the runner does not patch stubs or invoke the host's libraries.

`libSystem.B.dylib` supplies `__exit`, ARM `memset`, and one writable 32-bit `errno` for this single-threaded process. `libobjc.A.dylib` supplies the limited direct-method `_objc_msgSend` described above. The [fixture](dynamic-exit.S) wraps Clang-compiled iPhone ARMv6 code in a classic executable because current LLD does not link ARM32 Mach-O. The [ordinal client](ordinal-client.c) fills two bytes at a relocated `errno+1`, checks the word through the non-lazy `errno` slot, and sends a message to an instance whose method consumes both its field and an argument. Ordinary launches exit 40, 56 with two extra arguments, and 40 on a fresh launch. Clearing the relocation addend makes the same client exit 1; assigning the send to libSystem refuses entry.

The four Objective-C send entries share one guest method search. `objc_msgSendSuper` starts at the class in `objc_super` and passes the original receiver to the method. For structure results, `objc_msgSend_stret` and `objc_msgSendSuper_stret` preserve the hidden result pointer. Compiled clients check a returned structure containing the original receiver, selector, register argument and stack argument. The super-send clients give the receiver an empty subclass method table so an ordinary send cannot pass in its place.

Unchanged Sudoku resolves **108 of 108 reference records**, including the 36 external relocations. Both launch modes execute the CRT at `0x2310`, call the original `main` at `0x2534` and enter `UIApplicationMain`. Plain launch stops at the display-metadata request. With both original puzzle resources selected, `darwinrun --display-info --focused-work-surface Sudoku` opens the board. The [release gate](check-sudoku-window.py) boots x86_64 Space, clicks an empty cell, checks the game's “Not Solved” response, dismisses it and revokes focus. No game logic or Apple runtime is linked into the test. `ARM_EXEC_TRACE=1` enables an instruction trace with the same limits.

The [MobileTerminal v85 release](https://storage.googleapis.com/google-code-archive-downloads/v2/code.google.com/mobileterminal/Terminalv85.zip) uses two non-lazy pointers to globals in its own `__common` section. The loader preserves them only when each address matches the defined symbol inside that section. They do not request library exports. The [Mach-O gate](../../scripts/check-arm1176-macho.py) checks each release executable's SHA-256 before packaging it.

[MobileTerminal v69](https://storage.googleapis.com/google-code-archive-downloads/v2/code.google.com/mobileterminal/Terminalv69.zip) declares `ShellView._keyboard` as `^@`. The ObjC1 loader checks the four-byte pointer slot, not the size of the referenced object. This release also imports `fwrite`. The [ARM implementation](fwrite.c) writes only to stdout and stderr through the same grant-checked byte writer as `fprintf`. It rejects 32-bit length overflow and counts complete items. The [SDK check](check-resource-stdio.py) exercises embedded NULs, zero lengths, wrong streams, overflow and denied output independently of the app.

For v85, Space binds **73 of 73 external reference records** (stubs and lazy pointers count separately). The original CRT at `0x1b70` reaches `main` at `0x1da0` and `UIApplicationMain`. Plain launch stops at the display metadata request. With `--display-info --focused-work-surface`, the app loads both PNGs, logs `<UIImage: 0x1c03c0>`, configures `ShellView` and calls `forkpty` at `0x3210`. By default the child finds neither `/bin/login` nor `/bin/sh`, writes to the PTY, sleeps and exits 1. The parent's `SIGCHLD` handler calls `wait` at `0x2e04` and exits 1. A separate control returns the child's changed status (37) through the parent.

With `--bundle-helper Guest/bin/sh` in addition to both PNGs, the unchanged child calls `execlp("/bin/sh", "sh", NULL)` at `0x3298`. The replacement writes a prompt and blocks reading the slave. The parent logs `Child process: 2` and `master fd: 7`. Its original `heartbeatCallback:` reads the master at `0x2b54`. `ShellView` sends each captured character to that descriptor at `0x23b8` and disables capture while inserting output, so it does not feed the child's output back as input.

The [focused test](check-focused-input.py) boots the release at 640×480, sends PS/2 keys and compares the prompt, `echo fish` and `echo sky` output against independently projected glyphs. `exit 256` must print `invalid status` and leave the child running. `echo still here` must append to that same transcript. `exit 43` returns to Space through the release's wait handler, which exits 1 regardless of child status.

All six releases first render `echo fresh` output, receive `echo pending` without Return and quit through UIKit with Ctrl-Q. The parent exits 0. A fresh prompt and a different command's output on relaunch check both transcript and input isolation. This is separate from the shell's exit and loss of focus.

After `exit 43`, `stty size` on relaunch queries the PTY through the ARM child's `_ioctl` import. The app displays `15 41`, the rows and columns it passed to `forkpty` at `0x3210`, rather than its 320×210 pixel dimensions. The test then checks `test: not found` and revokes focus with Tab. Without focus the event loop refuses entry. The raw PTY does not echo typed input; only child output is visible.

The ARM shell consumes Backspace or DEL before tokenizing a line. Each removes one pending byte, even across reads, and leaves an empty line alone. An invalid or oversized line stays invalid until the next line terminator. The focused test erases an extra character from `echo redx` and checks that the original app draws `red` without changing earlier output.

The [July 2007 iphone-binutils driver](https://github.com/BackupTheBerlios/iphone-binutils-svn/blob/19d758a75114c5f93f77354769a2562a460e6d31/trunk/driver/arm-cc-specs.in#L17-L20) adds `-larmfp` by default. No undefined symbol uses ordinal 9, but the exact bare `libarmfp.dylib` (timestamp 1185779324, current/compatibility 0) is mandatory. A changed timestamp still refuses entry with 73/73 bindings. The [two original helpers](https://github.com/BackupTheBerlios/iphone-binutils-svn/blob/19d758a75114c5f93f77354769a2562a460e6d31/trunk/libarmfp/armfp.c#L1-L11) have no constructor. The [RX guest provider](../../services/darwin-armv6-armfp.c) implements the [corrected unsigned semantics](https://github.com/BackupTheBerlios/iphone-binutils-dev-maillist/blob/5c168cd1236dd99f6a1eb9b1a0b76c0fefc668e0/2007-August.txt#L26-L47), not the July signed-cast defect or a byte-identical original dylib. [check-libgcc.py](check-libgcc.py) runs an [independent guest](armfp-sdk.c) through `___floatunsidf` and `___floatunsisf` (exit 150). It checks returned bits in r0:r1 and r0, including ties around 2²⁴ and UINT_MAX, write denial, wrong identity, wrong owner and unknown helper.

The release sends `initWithContentsOfFile:` at `0x2fa4` and `0x2fc8`. The [isolated SDK guest](image-sdk.m) looks up the release's `Default.png` (320×460 RGB) and `vanish.png` (320×8 RGBA) through `NSBundle`. The 12-byte `UIImage : NSObject` owns an uncached `imageRef` at +4, not a CoreSurface. The detached layer independently retains the raster until replacement, clearing or destruction. A failed initializer releases its receiver and returns nil. Exit 148 checks dimensions, pixel samples including the alpha ramp, ownership, slot reuse, nil, unselected, truncated and bad-CRC inputs. Separate launches deny raster writes and reads after replacement or final release.

The [decoder](bundle-png.h) runs in the Space CPL3 translator. It matches exact selected bundle rows and reads them through the linked libSystem. The build uses the same pinned S5LBox revision for zlib inflation. This profile accepts noninterlaced 8-bit RGB/RGBA PNGs up to 64 KiB and 262,144 pixels, with two live read-only ARM rasters and 16 selected-file attempts per activation. The private representation is width, height and straight RGBA8 bytes, not a public CoreGraphics API. Only push-button backgrounds present these rasters. There is no color management or host filesystem fallback.

MobileTerminal constructs two `UIImageView` instances with `init` and `initWithFrame:` (`0,408,320,8`), then sends `setImage:` at `0x3064` and `0x3078`. The [guest provider](../../services/darwin-armv6-imageview.inc) follows the [1A543a hierarchy](check-class-owners.py): `UIImageView` adds no ivars to the 52-byte `UIControl : UIView`. Controls track when enabled; image views additionally require a nonempty target list. No target registration or touch dispatch is implemented.

The [CoreSurface gate](check-coresurface.py) exercises the buffer path of `UIView(UIImageViewImplementation) setImage:` (`0x3240d7f8`). Its [SDK client](coresurface-sdk.c) supplies a test-owned `SurfaceProbe`, not a replacement `UIImage`. The view reads `coreSurfaceBuffer` and a by-value `size`, preserves the origin, resizes the layer and exposes the same backing via `imageRef`. The client checks shared bytes, replacement, clearing and reuse of both buffer slots (exit 147). A CF key, a released buffer and a non-nil source without either backing each fault.

MobileTerminal allocates `ShellKeyboard : UIKeyboard` at `0x334c` and sends `initWithFrame:` at `0x3398` with `(0,240,320,480)`. The [SDK guest](keyboard-view-sdk.m) checks this frame on the detached layer, resizing, the first keyboard's non-owning `activeKeyboard` identity and its removal at deallocation (exit 145). The 36-byte `UIKeyboard : UIView` and the 196-byte `UIKeyboardImpl : UIView` are separate [1A543a classes](check-class-owners.py). Two views share the return-key setting through the current implementation's byte at +188. UIKit's activation-private state holds the active pointer; the expanded read-only class records map at `0x19e000`, separate from the current graphics context at `0x19c000`.

The subclass test relocates the release's `_kbOut` ivar record and executes its unchanged `kbOut` instructions (`0x2b00..0x2b27`) before and after the observer sets byte +36 (exit 146). It checks non-owning tap delegates, replacement translations and heartbeat cancellation on teardown. `UIView` supports one default-mode heartbeat per activation, before each focused wait, not a periodic timer. Tap recognition, animation playback and on-screen keyboard artwork remain unsupported.

The [text view](../../services/darwin-armv6-textview.inc) follows [1A543a UIKit](check-class-owners.py): `UITextView` (404 bytes) inherits from `UIScroller` (328), then `UIView` (28). Its plain-text editor supports UTF-16 selection offsets and rejects edits beyond 255 UTF-8 bytes without changing the text. The renderer shows the last complete rows in the view using Space's control font and ASCII repertoire. The editor implements a narrow editing protocol, without WebKit or a DOM.

A pointer press that gives the view focus also places its insertion point.
The private editor keeps the last painted text bounds. The translator checks
the borrowed down event against the live seat generation and uses the same
row breaks and glyph advances as drawing. A tap below the text selects EOF.
UIKit backs up to a UTF-8 boundary if a hit lands inside a multibyte scalar.
There is no visible caret, drag selection or grapheme shaping.

The [SDK guest](textview-sdk.m) checks the base classes (exit 143), then a 420-byte subclass with the release's five relocated `ShellView` ivars and four unchanged ARM methods (exit 144). `setKeyboard:`, `setMainView:`, `stopCapture` and `startCapture` write the expected fields without changing inherited state. Overlapping the two one-byte `B` ivars must fail before entry. The subclass uses the provider initializer, not the app's full initializer.

The [guest loupe](../../services/darwin-armv6-loupe.inc) implements the detached 300-byte `UITextLoupe : UIView` verified against [1A543a UIKit](check-class-owners.py). `initWithFrame:` creates a detached layer and initializes the first-update flag. `clearPoints` resets all 16 point/time pairs to `(0,0)` and `-1` without moving the index. `setTopConstrained:` changes the vertical offset from 60 to 30 points; `setWebView:` retains the new source and releases the old one. No WebKit rendering, zoom, timers or stock magnifier drawing is available.

MobileTerminal's `UITextLoupe(black)` at `0x64e0` supplies just `drawRect:`. Its ARM code returns without drawing. The [SDK guest](loupe-sdk.m) tests the provider alone, then separately sends `drawRect:` to a fixture subclass with the release's unchanged `0x1e74..0x1e9b` method. A trap substituted at that method's entry must fault. This proves the send, not category registration or application entry.

The release defines `UIKeyboardImpl(disableAutoCaps)` at `0x6500`. Both `autoCapitalizationPreference` and `autoCorrectionPreference` return `NO` in that category. The [guest provider](../../services/darwin-armv6-keyboard.inc) implements the underlying 1A543a class, not those overrides. Without stored defaults, the two preferences start enabled. The [SDK client](keyboard-sdk.m) checks the independent BOOL fields, shared identity, retention across `releaseSharedInstance`, exhaustion and reuse. Two detached 196-byte instances fit in activation-private UIKit memory outside Foundation's 96-byte slots. Only shared construction is supported; there is no general view-tree integration, keyboard input or defaults store. A separate [observer](category-client.c) in a derived copy checks both original override IMPs and the provider's `retainCount` (exit 151). Substituting a trap at `0x1e50` must fault.

Both keyboard paths allocate a fresh `UIAnimator` and send `addAnimation:withDuration:start:` (`0x2674`, `0x2a28`) with a half-second duration and `YES`. The [guest provider](../../services/darwin-armv6-animation.inc) follows the 1A543a 32-byte layout, lazy owning array and LCD start/stop accounting. It samples Space's SYSTEM_CLOCK at 100 Hz. The [SDK client](transform-sdk.m) checks the ARM Darwin split double argument, transform endpoints, immediate and delayed start, duplicate-running refusal, timestamp fractions, removal and deallocation (exit 139). The profile supports detached LCD descriptors only. No automatic heartbeat, frame playback, delegate callbacks or keyboard presentation is implied.

MobileTerminal reads up to 254 bytes and constructs an `NSString` using the default C string encoding. The [SDK client](files-sdk.m) exercises that size separately from the app. Foundation copies up to 255 bytes per string, accepts ASCII and UTF-8 (the default), and counts and indexes UTF-16 code units. Invalid input returns nil. `NSMutableString` supports capacity hints up to 255, append and replacement. An oversized mutation or invalid index traps. Retained strings survive pool drainage. These operations use guest memory only and do not widen the 191-byte printable ASCII path limit.

MobileTerminal's child calls `sleep(5)` after a failed shell lookup or launch. The translator acquires, polls and releases a SYSTEM_CLOCK right at CPL3 without granting the child general Mach messaging. The parent and child share ten seconds of requests per activation. Each wait permits one million samples and includes one extra 100 Hz tick for the first partial tick. It returns unslept seconds on denial, exhaustion or clock failure. This synchronous wait also stalls the parent. It does not park a scheduler thread or handle signal interruption.

The [clock check](check-mach-rights.py) brackets both direct and `forkpty` child sleeps with Space shell ticks. It checks the parent's host right and remaining delay budget after reaping the child. With `--no-timer-kernel`, both callers get all five seconds back.

MobileTerminal tests `/bin/login` and `/bin/sh` for existence. The [resource client](check-resource-stdio.py) verifies that both are absent and that `stat` can inspect a selected resource with both stream slots occupied. The 96-byte ARM32 layout comes from [historical XNU](https://github.com/apple-oss-distributions/xnu/blob/985ec876e7691957695ae644b4b72a6dc07dde7d/bsd/sys/stat.h#L178-L205). The loader accepts libSystem 94.0.0 timestamps 1180124525 and 1191998025 only. MobileTerminal tests just the return value. Chess r23 passes `r7-120` to `_stat` at `0x7de0`, reads a halfword at `r7-112` and tests owner execute permission. Its next local starts at `r7-20`. This matches mode at byte 8 and rules out the later 108-byte record, which would overwrite that local. The client checks both builds with a sentinel immediately after byte 95 and verifies refusal of an unknown timestamp.

`strerror` copies Space's Darwin diagnostics (0–106) into a guest buffer valid until the next call. Unknown codes return `Unknown error: N` and set `EINVAL`. `abort` terminates a child with `SIGABRT` in its parent's wait status. The outer translator reports 134 for a top-level abort. There is no core dump or custom abort handler.

MobileTerminal reads its descriptor flags and requests `O_NONBLOCK`. The SDK client exercises that `fcntl` sequence on a pipe. `F_GETFL` reports the endpoint direction and nonblocking mode. `F_SETFL` rejects blocking mode and unsupported status flags with `EINVAL`. `F_SETFD` and `F_GETFD` track `FD_CLOEXEC` separately for each endpoint and clear it on close.

`execve` accepts one replacement per `fork` or `forkpty` child. `execlp` is limited to terminal children. A bare name selects only a packaged file directly under the flat bundle root. The [loader](guest-exec.h) checks a small libSystem import set and up to 32 argument and environment strings combined in one stack page. The complete file and all zero-fill sections share 16 KiB. The [child](exec-child.S) checks that `__bss` and `__common` start at zero and retain distinct writes across pipe waits. The Mach-O gate also checks `ENOEXEC` when their combined size exceeds the remaining space.

Use `--bundle-helper child` for the replacement. A normal `--bundle-resource child`
remains readable but returns `ENOENT` from executable lookup. The gate checks
both bare and absolute names, conflicting selections and an unknown record role.
Rebuild the translator as well as the kernel when migrating existing images.

`execve` copies the caller's vectors; `execlp` supplies an empty environment. Only a successful replacement drops direct child aliases marked `FD_CLOEXEC`. The child keeps its remaining instruction budget and cannot search the host or start a system shell.

Only the running PTY child can use the exact `/bin/sh` path for `stat` and `execlp`. This requires an explicit record-26 selection of `Guest/bin/sh` under the current flat bundle. `stat` returns the selected file's metadata with execute bits; `execlp` still validates the ARM image and its imports. Neither `sh` nor `/bin/login` names this resource. The Mach-O gate checks an unselected file with an identical selected decoy, a refused import and a valid [ARM interpreter](shell.c). It sends split `echo` commands with different arguments, checks the error for an unknown command, and reaps `exit 43`. This fixture accepts whitespace-separated words on lines up to 95 bytes. It has no quoting, expansion, pipelines or external commands.

The [ARM pipe client](pipe-client.c) uses `dup2` in a `fork` child to redirect stdin and chain stdout to stderr. Each child alias borrows stdout, stderr or an open pipe endpoint (5–12). Closing an alias leaves the parent's endpoint open. Slots 3 and 4 remain private to the translator. Parent and PTY calls to `dup2` return `ENOTSUP`.

After `execve`, a child reading an empty inherited pipe yields to the parent if the parent still owns the writer. A successful nonempty write or closing the last writer retries that read. Closing a shared slot immediately denies the parent further access; the translator reserves the backing until the last child alias closes or the child exits. The `X=1` case uses nonadjacent input slots, checks `WNOHANG` before input and after the response, then sends EOF and reaps status 37. The preloaded case still completes without yielding.

The parent checks binary output, its unchanged stack, data and errno, and the child's exit status of 37. `waitpid` accepts the child's PID or −1. A wrong PID or a second reap gives `ECHILD`. Only `WNOHANG` is supported: it returns zero without changing status while the PTY child waits for input. `wait` uses the same exit record.

`forkpty` uses two launch-owned pipes for one raw terminal. The parent receives a nonblocking master. The child reads stdin and writes stdout and stderr. An empty child read restores the parent; writing input resumes that read. Both snapshots must fit together in the 96 KiB loader buffer during each switch. After exec the child has private sections and errno, so its snapshot needs only registers, signal handler and stack. Blocking wait while the child needs input returns `EAGAIN`. Closing the master then reports `SIGHUP` through the wait status. The client checks two binary exchanges, `TIOCGWINSZ` on both sides, `SIGCHLD` delivery on write, EOF, hangup and cleanup after partial allocation. There is no terminal name, termios, line discipline or job control.

In a terminal child, `perror` sends the linked Darwin error message through the slave's stderr. The parent reads the diagnostic from the master alongside the child's output. Closing descriptor 2 makes the next diagnostic fail with `EBADF` without falling back to serial. The parent's stderr stays unchanged.

`signal` supports only Darwin `SIGCHLD` (20). The child inherits the disposition, but its changes do not affect the parent. Once the interpreter restores the parent, the ARM `fork` wrapper calls its guest handler before returning the PID. The client reaps exit status 43 inside that callback and checks that `SIG_IGN` leaves no waitable child. This synchronous delivery does not interrupt arbitrary instructions or implement other signals.

For writable regions larger than one page, the snapshot stores a marker instead of copying each all-zero page. Restoration clears those pages even if the child wrote to them. This lets a sparsely occupied Foundation arena fit alongside the interpreter state. The SDK check forks with a live mutable string, appends to it and drains the pool in the child, then verifies the original string, ownership and further mutation in the parent.

This is child-first execution within one interpreter activation. The translator reuses the 96 KiB input buffer after loading to save registers, stack, heap and writable regions. It refuses snapshots that do not fit, out-of-line port mappings and open bundle streams. A visible window stays with the suspended parent. One child may be outstanding. It can read inherited pipes, write to pipes or standard output/error, and inspect selected file metadata. The [stream client](stdio-client.c) checks a selected file and both missing shell paths in the child, emits `printf` and `perror` diagnostics, and verifies the parent's original stat buffer and errno after exit. Unsupported child traps or memory faults terminate the activation. Parent and child share the instruction budget. This is neither a separate hardware domain nor a concurrent pseudoterminal session.

The single guest thread's `__error()` returns the address of its existing writable `errno` cell. The [conversion client](atoi-client.S) compares the two addresses, writes through the accessor and reads the direct import after valid, invalid and overflowing conversions.

The [Foundation log client](log-client.m) passes objects and signed integers in registers and on the ARM stack. Guest `NSLog` formats `%@` via `description` and `UTF8String`, accepts `%d`, `%i` and `%%`, and writes to stderr without a timestamp or process prefix. Lines exceeding 512 bytes including the newline and unsupported formats fail before output. The gate checks that a rejected `%f` emits no partial line and the next launch still logs normally.

At `0x2f20` the release calls `CGColorSpaceCreateDeviceRGB`. At `0x313c` and `0x3164` it passes the space and two different stack arrays to `CGColorCreate`. The [ARM provider](../../services/darwin-armv6-color.c) copies each four-float RGBA value and retains its color space. The final `CGColorRelease` releases that reference. Both object types use the existing 4 KiB guest heap. The [SDK client](color-client.c) changes the caller's array, releases its space, and reads the color and its borrowed space after repeated allocations. The [geometry client](point-client.c) independently checks all six floats of a translation. Neither client acquires a display grant. `UITextView` retains its text color at offset 356. Setting it to nil restores black. Three control launches reject reads after replacement or final release of text and background colors. Other color spaces, color management and general CF ownership remain unsupported.

**Cross-toolchain libgcc.** Ordinal 9 is mandatory despite having no direct Sudoku references. Its install name is `/usr/local/arm-apple-darwin/lib/libgcc_s.1.dylib`, timestamp 1195628330, compatibility/current 1.0.0. The [historical ARM Darwin toolchain](https://github.com/NickThePowerful/iphone-dev/blob/f3ba993a2e2eb80bc51c84fee5bccdf209a60697/llvm-gcc-4.2-iphone/gcc/config/arm/t-darwin#L1-L4) builds the four word-sized signed/unsigned quotient/remainder helpers. Space maps its [independent ARM implementation](../../services/darwin-armv6-libgcc.c) RX, with no syscall or guest write grant. MobileTerminal's ordinal 8 selects the same four helpers for the exact 1A543a `/usr/lib/libgcc_s_v6.1.dylib` identity (1180212261, 1.0.0/1.0.0). The [SDK guest](check-libgcc.py) calls the helpers under each identity and rejects a changed firmware timestamp. Pass `--v6-owner /path/to/libgcc_s_v6.1.dylib` to verify the install name and external definitions 126–129 offline. No firmware instructions are mapped. Division by zero traps rather than returning a fabricated result.

[cctools](https://github.com/apple-oss-distributions/cctools/blob/878eed75d31257235bfcabda5357130eaa63f41e/ld/dylibs.c#L88-L104) stamped the ID at link time. [dyld-97.1](https://github.com/apple-oss-distributions/dyld/blob/038de1519d13a9bd83d8580aa41d84031a754a04/src/ImageLoader.cpp#L615-L645) compared compatibility versions; a changed timestamp invalidated **prebinding**, not the dependency. Space uses exact owner lookup, no prebound addresses, and supports only this declared compatibility line. A later recorded current version does not raise the minimum. Unknown imports, a newer compatibility minimum or an inconsistent current version refuse entry.

For the classic CRT profile the translator checks local and exported definitions against their sections; it ignores bounds-checked two-level hints and checks both forms of A32 stub against the actual lazy slot's nlist. `__TEXT,__const` is RO/NX. The eight-byte `__DATA,__dyld` receives two [guest function addresses](https://github.com/apple-oss-distributions/dyld/blob/038de1519d13a9bd83d8580aa41d84031a754a04/src/ImageLoaderMachO.cpp#L2628-L2655) and is sealed read-only. The first refuses unexpected lazy binding; the second looks up the delayed initializer call. Images with initializer/terminator sections are not admitted, so the delayed list is empty. The optional termination lookup returns false and NULL; arbitrary dyld APIs are not supplied.

**CoreSurface storage, not presentation.** The [owner and SDK gate](check-coresurface.py) checks the release's ordinal 7 against the 1A543a image's install name, timestamp and versions. Sudoku has no direct CoreSurface imports; UIKit has 15 and LayerKit has 30. UIKit calls `CoreSurfaceBufferCreate` at `0x323c161c`, locks at `0x323c162c` and unlocks at `0x323c164c`. Both calls pass mode 1 in `r1`; the [historical third-party header](https://github.com/NickThePowerful/iphone-dev/blob/f3ba993a2e2eb80bc51c84fee5bccdf209a60697/include/include/CoreSurface/CoreSurface.h) omits that second unlock argument. The gate checks SDK types, release call sites, prebound addresses and CF string key payloads without distributing the frameworks.

The [ARM provider](../../services/darwin-armv6-coresurface.c) reads five boxed integer fields from the guest dictionary: width, height, byte pitch, BGRA format and allocation size. Up to two detached buffers share the activation's existing 4096-byte RW/NX heap. The guest receives an owned handle, a zeroed pixel allocation and coherent getters. Final `CFRelease` returns the allocation to the heap. CF ownership here covers only those live buffers and the provider's immortal key strings; it is not general CF runtime support. Unknown fields, global or named memory requests, other formats and VRAM locks are not implemented. These buffers cannot submit damage, give out a global ID or map the compositor's work pixels. The focused-window and seat contracts remain separate.

The [offline owner check](check-class-owners.py) matches each import ordinal to an exact 1A543a dylib ID and its external definition table. All 18 class dependency slots (including the already supported pool) name `N_ABS | N_EXT` symbols with value zero. A zero is not an Objective-C receiver. The binder accepts a zero-addend external long relocation only when the corresponding guest class is in the selected provider tables; `__cls_refs` is connected separately. No mapping or new permission is needed for an absolute zero.

| Owner in Sudoku | Bound class dependencies |
|---|---|
| UIKit | UIApplication, UINavigationBar, UIWindow, UIHardware, UIView, UIAlertSheet |
| CoreFoundation | NSObject (two slots), NSArray, NSMutableArray, NSMutableDictionary; guest implementations in Foundation |
| Foundation | NSAutoreleasePool, NSNumber, NSKeyedArchiver, NSKeyedUnarchiver, NSFileManager, NSBundle |
| libobjc.A.dylib | Protocol |

The [SDK clients](check-objc1.py) read the zero slot, then send `class`, `alloc`, `retain` and `retainCount` through the independent connected receiver. The existing UIKit geometry, navigation and event clients exercise the limited provider methods; this does not establish a full UIKit implementation. No new entry is made for UIResponder, which the guest implements but Sudoku does not import as a dependency.

**Selected bundle files.** `mainBundle.bundlePath` uses the flat `.app` path from the activation, not `argv[0]`. Top-level resource lookup, existence and directory enumeration see only the selected SPBFILE1 rows and their implied directories. The guest uses the existing path-at trap; it cannot open a host directory. Paths are bounded to 191 printable ASCII bytes. Enumeration of a directory of files preserves selection order; nested traversal is not implemented. The dictionary copies string keys (up to eight), retains values, balances replacement and removal, and releases remaining entries at teardown. The keyed archive classes have their `NSCoder` parent and 72-byte instance layouts. Their file APIs explicitly stop the guest; neither forged success nor synthesized save data is available.

**Binary reads.** `NSFileHandle` shares the two read-only bundle streams with guest stdio. `closeFile` or deallocation returns the slot. `readDataOfLength:` accepts up to 256 bytes and returns an empty `NSData` at EOF. Larger requests return nil. The [SDK client](files-sdk.m) checks short reads, embedded zeros, retained copies after pool drainage, unselected files and reuse of both slots. This does not expose a host descriptor or support pipes.

The [SDK gate](check-foundation-files.py) extracts the unchanged `gameDataExists` and `pathToDataFile` IMPs (`0x527c..0x53ab`), selector and class refs, send stub and CFSTRs into a separate guest. Selecting `game.dat` changes the observed predicate from false to true without changing its code. Reordering two selected original puzzle files changes enumeration order. The [SDK driver](files-sdk.m) also verifies dictionary ownership and archive refusal. This is not a board launch.

**Alert sheets.** The [owner check](check-class-owners.py) reads the 1A543a `UIAlertSheet : UIView` class, its 96-byte layout and its method signatures from UIKit. The link word at `0x601c` is zero; the receiver at `0x8018` is a class. The sheet assigns its delegate at byte 28 and retains its context at byte 44. It owns up to three buttons. `addButtonWithTitle:` returns a sheet-owned 84-byte `UIPushButton` with a retained title at byte 52. `presentSheetFromAboveView:` records the anchor before it joins the window. At popup the anchor must belong to the visible key window. The profile draws a centered panel rather than sliding it from the anchor.

Configuration does not present anything. `popupAlertAnimated:` immediately draws the sheet above managed window content on the active focused work surface; it does not implement animation, SpringBoard windows or general alert-sheet layout. Buttons use zero-based default indices and one-based delegate tags. While a sheet is shown it owns pointer contacts; keyboard events cannot reach the covered view. Dismissal releases the presentation retain and repaints the content. The [navigation gate](check-navigation.py) checks scanout at both scales, uses the original `alertEvent:` and `alertSheet:buttonClicked:` IMPs, and distinguishes the Yes callback's `newGame` send from No and OK. Its board receiver is an observer, not a game generator. Missing focus refuses popup even if the alert was configured and the window has a writable surface.

**Arrays.** On 1A543a, CoreFoundation's `NSArray` and `NSMutableArray` have four-byte public instances. Space keeps their elements in the Foundation RW/NX region, outside the fragile object. Each array fits 62 references in its existing 256-byte private payload alongside the count and item pointer. A larger reservation or the 63rd insertion leases one of twelve stores of 128 references. Moving the references preserves their retain counts. Clearing or releasing the array releases each occurrence and returns any leased store. Only the mutable subclass implements `addObject:`. `initWithArray:` copies the references, not the backing. A factory result is autoreleased through the current guest pool.

The [SDK client](array-sdk.m) executes Sudoku's two original argument sequences and sends (`0x2ab0..0x2acb`, `0x2b5c..0x2b6f`) on the connected array receiver. It reads back the original Yes/No and OK CFSTRs in order, then drains the pool. This tests buttons, not `UIAlertSheet`. Another client appends to an 80-element array and reads indices 79 and 80. An independent loop appends 81 elements one at a time and reads the final element in one process turn. It reuses three constant objects: it does not allocate 81 cell instances or run `initCells`.

**Constant strings.** The [loader](../../services/darwin-armv6-macho.c) accepts a zero-addend external long relocation at the `isa` of each 16-byte record in `__DATA,__const` or `__DATA,__cfstring`. Each record must describe `0x7c8` ASCII with a bounded length and trailing NUL in a read-only C-string section. An empty literal can instead point inside a declared zero-fill section, as in MobileTerminal. The binder redirects its bytes to the NUL in its own sealed length field. After binding, descriptors and class/method tables are read-only and non-executable; only [guest methods](../../services/darwin-armv6-cfstring.c) are executable. The [SDK check](check-cfstring.py) reads a compiler-emitted literal and, in a separate executable, the 18 original Sudoku records and their bytes. Neither UTF-16 nor mutable strings are supported by this ARM profile.

**Owner evidence.** Sudoku imports `___CFConstantStringClassReference` from CoreFoundation, current version 410.0.0 and compatibility 150.0.0. `--cf-owner` checks the ARMv6 CoreFoundation in the [1A543a restore](https://ipsw.me/download/iPhone1,1/1A543a) ramdisk `694-5259-38.dmg` (dylib SHA-256 `9db8612f16772e2593b5ac2dca7dedace149b8ec518c3b045bae0057dc01f46e`). It defines that symbol as external `__DATA,__data` at `0x383e73b8`. The install name and versions agree; the ramdisk build timestamp `1182292708` differs from the client's `1180212516`. This is an offline ABI check, not loading or authenticating Apple code at runtime. The binder uses the declared ordinal, full install name, compatibility version and checked relocation site; it never uses Apple's address.

At `0x4e2c`, `-[SudokuController print_board]` calls the `_printf` stub (`0x5f84`, slot `0x60e4`) with the format `"%d "` in `r0` and a cell value in `r1`. The row newline calls `_putchar` directly. The [formatter](printf.c) is compiled for `armv6-apple-ios2.0`: for word-sized conversions the first three variadic arguments occupy `r1`–`r3`, followed by words on the caller's stack. It accepts literals, `%%`, `%d`, `%i`, `%u`, `%x`, `%X`, `%s`, and `%c`. Floats, lengths, widths, flags, `%n`, and incomplete conversions return `-1` with `EINVAL` before output. No native formatter receives a guest format, pointer, or `va_list`. Successful calls return the byte count; output denied by the serial grant returns `-1` and `EACCES`. String reads and formatting consume the usual guest bus and instruction budget.

The [ARM client gate](check-heap.py) separately executes the release's original `print_board` method, literal and stubs at their original addresses on a fixture receiver. It verifies all 81 printed values, including `-7` and `64`. This is serial stdout, not the graphical board or a full release launch.

Chess r23 passes `__sF + 176` (stderr) to `fprintf` at `0x7e04` and flushes that stream at `0x92d8`. The libSystem 94 profile exposes three read-only 88-byte records. Only stdout and stderr accept formatted output. The same ARM formatter reads variadic words starting at `r2` for `fprintf`, then writes through the selected descriptor one byte at a time. Both outputs are unbuffered, so `fflush` has no pending bytes to drain. The SDK check covers register and stack arguments, invalid output streams, `fflush(NULL)` and serial denial.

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

Space's [bounded reader](../../services/darwin-armv6-objc1.c) connects up to 16 classes defined in one preferred-address image with version-7 modules. It validates the local graph, names, single method lists and executable IMP addresses before writing any guest fixup. It seals the ObjC records read-only before entry. A matching `LC_LOAD_DYLIB` for `/System/Library/Frameworks/Foundation.framework/Foundation` (compatibility 300.0.0, as in the release) selects a [Space-built ARM provider](../../services/darwin-armv6-foundation.c). It contributes `NSObject`, `NSAutoreleasePool`, the array classes and the number classes. The reader uses their linked ARM addresses, names, parent links and instance sizes, not class definitions supplied by the test harness. Missing parents and duplicate class names are errors. This does not load Apple dylibs, intern selectors globally, run class initialization hooks, or forward unknown messages.

The early category profile accepts zero-padded class pairs without `__image_info` and up to 16 instance-only, 28-byte categories, one per selected provider class. It prepends validated methods to the provider's list on one activation-private read-only page. Class methods, protocol combinations, duplicate targets, nonzero padding, non-executable IMPs and unclaimed records are refused. Both 12-byte stub forms (`ldr pc,[ip]` and `ldr pc,[ip],#0`) must load the exact matching lazy slot.

The [class-send gate](check-objc1.py) extracts the original `0x2580..0x259b` instructions, PC-relative literals and `0x5dc4` stub from the digest-checked release at test time. It executes them **in a separate ARM executable**, using a local `CheckChild` class and a [compiled `+[CheckRoot class]`](objc1-class.m). The child has no matching method. The observer sees the child class address (`0x8080`) in `r2` and checks the metaclass links, exiting 93. Compiling the IMP to return the metaclass instead changes the result to exit 1. A missing superclass, cycle, invalid IMP and invalid class-name pointer refuse entry; a selector miss faults, as does a store to the connected class.

The Foundation variant executes the original `main` prefix (`0x2534..0x259b`), including the two pool sends, and branches to an [ARM observer](foundation-client.c) **before** `UIApplicationMain`. The executable defines just one `CheckChild : NSObject`, with no methods. In two layouts its `+[NSObject class]` result in `r2` follows the child record to its new address. The observer checks the parent/metaclass links, object `isa`, zeroed storage and `init` identity. Then it drains an inner pool, verifies only its objects become reusable, releases the outer pool, and verifies a retained object stays live until its balancing release. Both layouts exit 95. Omitting the Foundation dependency reports `CheckChild requires superclass NSObject`; requesting an unsupported compatibility version also refuses entry.

Provider IMPs execute in guest RX memory; class, method and selector data are R/NX. Selecting Foundation maps a fresh 65,480-byte RW/NX arena per activation, separate from the translator's packed image storage. Foundation selects one of 128 ordinary slots (up to 96 bytes) or four large slots (97–424 bytes) by class size for both application and provider objects. Main and worker pool stacks each support four nested pools and 32 pending releases. Allocation returns nil when the requested size class is full. The gates fill both size classes independently and verify that reusing a slot clears its ivars without changing its neighbor. Invalid pool operations and exceeding the queue or nesting limit still fault. `drain` and non-GC pool `release` send `release` to pending objects newest first. An object's final `release` sends `dealloc`.

**MobileTextEdit 0.2.0.** Pass `--mobiletextedit-020 /path/to/TextEdit.app` to
`scripts/check-arm1176-macho.py` with the [original archive](https://storage.googleapis.com/google-code-archive-downloads/v2/code.google.com/mobiletextedit/MobileTextEdit_0_2_0.zip).
The release checks for MobileStudio launch information under the guest's
`/var/root/Library`. Constructing this path grants no access. The readability
probe uses the existing bundle stream or private scratch API. Without a
launch plist, the guest opens a blank document. The QEMU test rejects an
unfocused loan, types into the focused editor, clears it with New, corrects
a typo, presses Save and continues editing. Ctrl-Q returns status 0 twice,
with a fresh blank editor accepting `again` on the second launch. This does
not prove document reopening or launching MobileFinder.

The ARM SDK check separately exercises CoreFoundation's `NSDictionary` and
Foundation's `NSPropertyListSerialization`, including swapped owner refusal.
The XML writer accepts printable ASCII strings, arrays and string-keyed
dictionaries up to eight levels below the root within one 192-byte `NSData`.
Other formats, oversized output and unsupported values return nil with an
error description. No plist reader or cross-application launch is provided.

**MobileTextEdit 0.3.0 and 0.3.1.** Both original images resolve 84/84
references and enter guest code. Pass `--mobiletextedit-030` and
`--mobiletextedit-031` with their respective `TextEdit.app` directories.
The 1187437395 build of `libarmfp.dylib` satisfies a dependency only;
it supplies no imports. Both releases have seven padded class pairs in
432 bytes, the same length as nine packed pairs. The loader distinguishes
them by the second packed metaclass pointer and checks every padding gap.
The release checks also reject an overlapping unsigned `_mode` ivar.
UIKit supplies the existing `UIPushButton` and both references
to `UITransitionView`. The [SDK guest](transition-sdk.m) exercises nested
containers, delegate identity, immediate replacement and detachment on
release. Style 0 replaces the child immediately. Styles 3 and 5 slide a
full-window child up or down in three intermediate frames, repainting front
siblings before each commit. Hit testing switches at replacement. Detached
containers refuse animation. The [navigation guest](check-navigation.py)
pushes two `UINavigationItem` objects, changes the top title and pops both.
It checks the centered glyphs, both buttons and restoration of the original
frame at 1× and 1.5×. The same guest constructs a `UITableColumn` with a
fractional width and distinct title and identifier. It replaces a visible
`UISimpleTableCell` title, releases the column and checks the glyphs and
cleared frame. The cell inherits `UIView`'s zero-frame layer initialization
through `UITableCell`. `UITextField` provides a bordered label, copied text
and a non-owning delegate. MobileTextEdit uses its own embedded text view
for editing. The QEMU gate checks that a key before focus leaves the page
blank. It clicks the editor, types `space`, presses and releases New, corrects
`drax` to `draft`, quits with Ctrl-Q, relaunches and types `again`. Both
exits must return status 0. The black area after a tap is space the app
reserves for a software keyboard. Input comes from the focused PS/2 seat.

The translator maps a zero-origin window to the work area's screen origin
only when display metadata is granted and both logical dimensions match.
The guest frame stays local. Presentation and input still need separate
grants. UIScroller distinguishes a drag from a tap until release or capture
loss; this does not implement inertial scrolling. Push buttons retain normal
and pressed backgrounds and pass the sender to one-argument actions. The
gate selects `FindInFinderButton.png` and `FindInFinderButtonPressed.png`
from each archive and compares both rendered crops to the original pixels.
It drags off the button, cancels Open, checks `/var/root/Untitled.txt` in
Save As and cancels again. Typing `s` must produce `drafts`.

On relaunch, the gate edits the destination to `/tmp/a` and checks the
field before confirming Save. The app copies the path, uses its last
component as the title and writes the document in Mac Roman. New must
clear the text. The test taps the editor, opens Recents, selects the row
and checks that Open restores `again`. The guest then shortens the text to
`ago`. A click after `a` followed by `l` must show `algo`, and Backspace
must restore `ago`. The guest saves over the same file and appends an unsaved `x`. New discards
that edit. The guest saves `blue` to `/tmp/b` and clears the editor.
Selecting the second row must restore `blue`. After another New, selecting
the first row must restore `ago`, without the old tail or the unsaved edit.
The app ignores write errors, so a title change alone cannot prove a save.
Finder launch remains unsupported.

The editor creates a recent-files array when its preferences are absent.
The [Foundation guest](files-sdk.m) separately checks reading selected XML
preference dictionaries up to 1,024 bytes, with up to eight keys mapping to
arrays of printable ASCII strings without XML entities. The test reads the
two recent paths even with all twelve large stores in use. `NSDictionary` can write up to 256 bytes of
XML to a guest scratch leaf using the existing property-list serializer.
The SDK test keeps `/tmp/prefs.plist` across a status-0 exit and checks the
arrays in a fresh process. Scratch writes truncate in place, so atomic
replacement returns `NO` before opening the file. MobileTextEdit requests
an atomic preferences write outside `/tmp`; its Recents list stays in memory.

The [table provider](../../services/darwin-armv6-table.inc) asks the guest
data source for the total row count and only requests cells intersecting
the viewport. It supports one column of 36-point simple cells, without
scrolling. The table retains the column and visible cells; the caller owns
the data source and delegate. The navigation guest reports three rows in a
two-row viewport. It verifies that a focused click selects the second row,
dragging across rows leaves that selection intact, and reloading one row
clears the old selection and pixels. The release checks above exercise the
editor, not selection from a populated recent-files table.

**MobileTextEdit v0.1.** Pass `--mobiletextedit /path/to/TextEdit.app` to
`scripts/check-arm1176-macho.py` with the [archived release](https://storage.googleapis.com/google-code-archive-downloads/v2/code.google.com/mobiletextedit/MobileTextEdit%20v0.1.zip).
The check pins the executable and compares the packaged bytes. This early
ObjC1 image has one class pair and no `__image_info`. There is no stride
padding between records to check. The loader still validates the class,
metaclass, ivars, method lists and superclass before entry.

`NSProcessInfo.arguments` copies strings from the ARM startup frame on first
use. The SDK test varies argv across activations and drains the caller's pool.
`UINavBarButton` inherits a copied title and one non-owning target with a
no-argument action for event mask 1. The focused seat delivers the action on
release over the same enabled button. Rendering uses Space's flat controls,
not firmware artwork. The default UIKit key handler maps Ctrl-Q to
`terminateWithSuccess`; application overrides retain their own key handling.

The QEMU check refuses an unfocused work loan, then verifies blank scanout
before a click, `space` after typing, the pressed New button and an empty
first line after the guest's `newButtonPressed` runs. Backspace on the empty
line does nothing. The test types `drax`, corrects it to `draft` with Backspace
and `ft`, clicks Save and appends `s` to verify editing continues. All eight
focused launches in the same VM exit with status 0. If the guest accepts the
key for local editing, Backspace deletes the selection or the previous UTF-8
scalar. It does not group combining sequences into grapheme clusters.

The second launch uses `darwinrun --display-info --focused-work-surface
--keep-tmp /tmp/note --scratch-copy TextEdit note`. The ARM translator takes the bundle root from
the packaged executable path, copies one selected direct child of at most
255 bytes to `/tmp/note` and passes that path as argv[1]. An omitted file,
traversal, absolute path or oversized input fails before ARM entry. The
original bundle stays read-only. This option does not grant a surface or input.

The editor reads `read me`, appends ` again` and displays its own Saved sheet.
The test checks the sheet pixels, sends a key while modal, clicks Close and
types a period. The delegate's `dismissAnimated:` dismisses immediately.
The app ignores the write result, so the sheet alone cannot prove a save.
A separate QEMU memory capture showed the scratch file contained exactly
`read me again` without the later period. The third launch opens the original
`/Applications/TextEdit.app/note`, which still reads `read me`.

An intervening launch copies the original over the private file but lacks
focused input. It exits 1, so the personality discards that copy. Reopen with
`darwinrun --display-info --focused-work-surface --keep-tmp /tmp/note TextEdit /tmp/note`.
The fourth focused launch renders `read me again` without the unsaved period.
Omit `--scratch-copy` when reopening: it seeds from the original. The
[session file](../../docs/personalities.md) stays in RAM only until reboot.

The app requests MacRoman through `stringWithContentsOfFile:encoding:error:`.
Bundle reads still use the existing selected-resource streams. The
SDK check also covers ASCII and UTF-8 validation, mutable strings, missing
and unselected paths, embedded NUL and the 255-byte decoded UTF-8 limit.
After New, Save calls `writeToFile:atomically:encoding:error:` without a
confirmation sheet. To create and reopen a document without a bundled note,
run `darwinrun --display-info --focused-work-surface --keep-tmp /tmp/mynewfile.txt TextEdit`,
click New, type, click Save and exit with Ctrl-Q. Repeat the command with
`/tmp/mynewfile.txt` after `TextEdit`. This sixth launch shows `draft`, without
the unsaved `s`, even after working on another file. Without `--keep-tmp`,
teardown discards the scratch file.

To choose a name without a bundled file, run
`darwinrun --display-info --focused-work-surface --keep-tmp /tmp/ideas TextEdit /tmp/ideas`.
Click in the blank editor, type and save. **New resets the destination** to
`/tmp/mynewfile.txt`, so skip it on this path. Repeat the command to reopen.
The last two launches check an explicit Return and a soft wrap. The private
UIKit rasterizer measures the same glyph advances it draws at 13 points and
wraps at character boundaries. Controls still fit their label on one line.
After relaunch, two Backspaces remove the wrapped `x` and the preceding `w`,
proving the visual break did not enter the saved document.

Only the main guest can read
and overwrite direct `/tmp` children through these string methods. The
translator checks the path and guest span before opening, closes each private
descriptor and leaves ARM stdio read-only. The SDK test checks MacRoman and
UTF-8, shorter overwrites, relaunch cleanup and refusal of traversal, atomic
writes, unencodable text and bundle writes.

String file operations return nil or NO on failure. A caller requesting an
error receives an autoreleased guest `NSError` with `domain` and `code`.
The stream bridge lacks a reliable underlying errno, so the SDK test checks
`NSCocoaErrorDomain` and the generic read (256) and write (512) codes.
The fifth focused launch opens `/tmp/note` without `--keep-tmp`. The file
is absent, but a click and `a` now produce an editable line instead of a trap.
The original app ignores write failure and displays Saved even for a read-only
bundle path. Use the scratch copy for editing. Open requires external MobileFinder.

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

The [launch fixture](launch-client.c) contains the unchanged `main` and executes its `bl 0x5db4` through the original UIKit stub. Its initializer returns a replacement instance. It checks the imported `UIApp` cell, nil argument and class, then presents its own key window. Without an active indicator or worker, [WAIT](../../protocol/darwin-surface-loan.h) sleeps until a delivered frame starts another bounded interpreter turn. The check observes QEMU's halted CPU before each PS/2 input. Foreground keyboard-downs use the borrowed record fields from 1C28 GraphicsServices’ `_GSCreateSyntheticKeyEvent` (`0x3098f630`). An overriding `handleEvent:` receives the real key, with a fresh autorelease pool per turn. Hover without contact generates no finger event. The default pointer handler forwards down, drag and up to the view hit on press when it implements the selector. This profile has no retained CF event, multitouch, general CF run loop, URL or suspended startup.

**Detached ARM execution.** Foundation retains the target and argument for one `NSThread` worker. The [translator](guest-thread.h) starts it at a fixed guest entry with its own 4 KiB non-executable stack and ARM/VFP state. Both contexts share the address space and instruction budget. A 512-instruction slice yields at the next application instruction, so a busy guest loop cannot starve its peer and a provider update is not interrupted mid-instruction sequence. Focused waits yield on a revalidated tick. The worker cannot acquire the seat, draw into the work surface or fork. This is neither a Space scheduler task nor a general pthread implementation.

The [SDK test](thread-sdk.m) requires a two-way handshake, separate autorelease pools and a retained worker that reports completion (exit 150). It posts two selectors from the worker and checks FIFO order, main-thread identity, argument ownership and synchronous resumption. A synchronous main-to-main send runs inline. The [launch client](launch-client.c) queues its readiness signal before creating the PTY and requires UIKit to deliver it after initialization but before the first key.

`performSelectorOnMainThread:withObject:waitUntilDone:` retains up to four calls per activation, including the call in progress. Overflow traps. Each UIKit turn drains the current batch with a pool per callback. A new post during the batch requests another focused tick. A waiting worker yields to main without acquiring its seat or a new instruction budget. There is no general run-loop mode selection.

The [pipe reader](pipe-reader-sdk.m) starts one worker after a selected non-PTY replacement blocks on input. When only the child holds the reply writer, an empty read yields to main and retries the ARM instruction within the same budget. The worker cannot read stdin. It checks the reply and `WNOHANG` before main sends EOF, then reaps status 37. A second case closes and reuses the pending reader on main. The old read fails and the new byte remains available to main. Both cases run twice and exit 151.

**Celestial items and queue.** Chess r23 passes bundle paths for `move.wav` and `select.wav` to `AVItem` at `0x8ba4` and `0x8c44`, then sets the select volume to `0.1f` at `0x8c84`. Celestial 1.0.0 selects its own guest code and read-only metadata alongside Foundation and libobjc, independently of UIKit and LayerKit. The [firmware check](check-class-owners.py) accepts `--celestial PATH` to verify the 8-byte item and 20-byte queue layouts and method signatures against 1A543a. Changing either relocation owner to Foundation refuses entry.

The [item guest](item-sdk.m) checks copied paths across pool drains, independent volume, path replacement and queue ownership. The bundle and queue probe runs without UIKit and again with all five providers selected (47 class records, exit 152). A build assertion checks that the combined profile fits the ObjC1 linker.

Each main-thread item points to 60 bytes in its zeroed Foundation side storage. It owns a nullable UTF-8 string (up to 255 bytes) and a binary32 volume (default `1.0`, outside `[0,1]` traps). Reads return a retained, autoreleased string. Successful initialization and replacement clear the error output; requesting an error object on copy failure traps. This is metadata only: no file access by the item, URL conversion, notifications, decoding or playback.

The [controller guest](controller-sdk.m) checks the 8-byte `AVController`, its non-owning delegate, retained item and stopped clock. Selecting a different item resets the position. With no output service, `play:NULL` returns `NO`; a non-null error output or negative seek traps. This test is separate from the original app.

**Chess r23 startup.** All 229 references bind. The later CoreSurface 1.0 build (1192063562) is accepted only without direct imports. The Mach-O reader skips local debug records and accepts a null-terminated argument vector among the sealed `__const` literals only when its pointers address immutable C strings. CRT images have 128 KiB for mapped sections and providers, separate from the 96 KiB input limit. The linker checks nested object-array dimensions before allocating the 280-byte board with its embedded 8×8 cell pointers. The release gate rejects a code pointer substituted into the vector and a ninth row overlapping the next ivar.

Chess calls the two-title navigation method at `0x3bcc` and selects style 5 at `0x3be4`. Space uses a graphite bar. `NSFileManager` returns `NO` at `0x8354`: the selected bundle permits neither creation nor replacement. The [files guest](files-sdk.m) checks both cases. `+[UIImage applicationImageNamed:]` at `0x5454` resolves an exact main-bundle leaf through `NSBundle`, decodes the selected PNG and autoreleases the wrapper. The [image guest](image-sdk.m) checks the pixels and rejects missing, malformed and traversal names. There is no implicit extension or image cache.

The release gate boots with and without selected resources. Without them the child reports a missing engine. Selecting `gnuchess`, its empty PID file, both WAVs and `pieceglow.png` gives the child a readable file without an execute bit. The app prints `gnuchess started` in both failure cases. Only its reader thread starts: an exited child can retain wait status without occupying a runnable context.

The bundled engine is a separate 261,296-byte ARM image with 321 indirect entries. Its `__bss` and two `__common` sections need another 850,400 bytes. Even an explicit execute grant would leave it outside both the 16 KiB [child loader](guest-exec.h) and the [reader's](../../services/darwin-armv6-macho.h) 96 KiB file, 1 MiB address and 256-entry limits. Its three library declarations, `__dyld` and imports such as `___lshrdi3` also exceed the child profile. A larger file buffer alone cannot run it.

The worker can query selected bundle names, read and close pipe slots 5–12, and use the existing virtual `kill` and `waitpid` paths. It gets no stdin, PTY, seat or drawing access. Chess reads EOF, closes descriptors 5 and 8, and reaps the failed child at `0x84d4`. The main thread configures the New Game sheet (White, Black, Cancel) and a separate result sheet before logging `Created ChessView`. It checks for saved boards and enters `newGame` with either an unselected path or the release's empty `board.plist`. The reader retries descriptor −1, gets `EBADF` and recursively calls `readLine` at `0x8974`. Both paths reach a translator memory denial during recursion. Neither path displays a playable board.

At `0x8868` the reader splits a dynamic string on a literal separator. Foundation preserves empty fields and copies the UTF-8 substrings so later mutation cannot change the result. Each enumerator retains its array and advances independently. `removeAllObjects` releases the elements and returns the backing store for reuse. The [array guest](array-sdk.m) checks cursor lifetime across pool drain and clearing followed by append.

`arrayWithContentsOfFile:` uses the same selected-resource streams as `NSFileHandle`. The [files guest](check-foundation-files.py) checks a separate, nonempty XML plist as well as missing, oversized, nested, truncated and trailing-data cases. The supported profile is at most 1,024 bytes, with a single array of printable ASCII strings up to 255 bytes each and no entity expansion. Unsupported input returns nil. This grants no write access and does not implement binary plists or keyed archives.

Chess allocates `AVQueue` at `0x8cec` and appends the move item at `0x8d24`. The [queue guest](queue-sdk.m) exercises two queues without UIKit and checks ordered reads, duplicate rejection, removals and release on teardown.

The queue uses a guest mutable array at offset 8. It supports main-thread access only, without lock or notification delivery. Successful append clears the error output. Duplicate append returns `NO` with a null error pointer; asking for an `NSError` on failure traps. Chess sends playback commands separately to `AVController`, so queue membership alone does not play sound.

Chess r23 sets style 5 on a `UIProgressIndicator` with a fractional frame. The [SDK guest](progress-sdk.m) checks 1A543a sizes, duration and repeated starts/stops (exit 149). The [navigation probe](check-navigation.py) starts an indicator, checks changing pixels without input at 100% and 150%, and verifies that stopping restores the underlying pixels. Active indicators request one wake at a time. After the seat rechecks focus, an empty wake starts a bounded idle turn without publishing an input event. UIKit samples the 100 Hz clock and repaints on discrete frame changes (12 frames, or 16 for small styles, one second by default). Space draws its own dot ring rather than loading device artwork. This does not implement general LayerKit animation or run Chess's engine.

**Window-local pointer events.** Sudoku's `mouseDown:` passes the event in r1 and the address of its `CGPoint` result in r0 (`0x31f8..0x31fc`). The [ARM event adapter](pointer-event.h) uses the focused window's last SPDP ENTER or MOTION position for a left press or release; motion with the button held delivers a drag. SPDP already accounts for the window's physical origin. The adapter converts pixels to logical points once, and lends a distinct read-only event identity to the principal for the duration of `handleEvent:`. The getter rechecks the live focused loan and writes exactly two binary32 values to checked ARM memory. A key event is not a pointer event, and an old identity cannot be used in a later callback.

The [event client](event-client.c) uses the ordinary foreground loop. With a work window at logical `(0,28)`, a PS/2 press at physical screen `(977,509)` returns `(977,481)` in the window at 100%; drag and release at `(934,522)` return `(934,494)`. At 150%, the same inputs return `(651⅓,311⅓)` and `(622⅔,320)` to binary32 precision. The [QEMU gate](check-focused-input.py) also checks missing grants, nil and forged events, a prior event during the next callback, hiding the window, a short result buffer, a key and launcher focus loss. This fixture does not dispatch to a Sudoku view.

The foreground loop makes one routing decision on a left press. A press on the navigation bar stays with the bar through release, even if a drag cancels the button. A press in the board goes to the principal's `handleEvent:`; moving over the bar does not steal the drag or release. Hit testing and `GSEventGetLocationInWindow` use the very same window-local point. Leaving the work area cancels tracking without manufacturing a release. The [mixed navigation check](check-navigation.py) exercises both crossing directions on real PS/2 input.

Explicit `terminateWithSuccess` and `terminate` invoke `applicationWillTerminate` on the principal before C `exit(0)` or `exit(1)`, as in UIKit `0x323b71f8..0x323b7318`. The fixture checks the hook and registered `atexit` handler in order. Missing seat and launcher focus loss fail the activation without either callback. Neither focus loss nor bare `_exit` is a system quit request. No Apple framework bytes are packaged or executed.

### Standalone UIView geometry

The contemporary [UIView header](https://github.com/NickThePowerful/iphone-dev/blob/f3ba993a2e2eb80bc51c84fee5bccdf209a60697/include/include/UIKit/UIView.h) adds three object pointers, a `float`, an `int` and one word of flags after the inherited `isa`. There is no inline rectangle. The release confirms the 28-byte prefix: its 36-byte `ZBBoardView : UIView` places `controller` at 28 and `_previousHit` at 32. It calls the superclass `initWithFrame:` at `0x2e08` and its `bounds` override calls `objc_msgSendSuper_stret` at `0x37a8`. The [geometry declarations](https://github.com/NickThePowerful/iphone-dev/blob/f3ba993a2e2eb80bc51c84fee5bccdf209a60697/include/include/UIKit/UIView-Geometry.h) return `CGRect` for both `frame` and `bounds`.

Sudoku requires LayerKit 0.1.0 at ordinal 4 but imports no symbol from it. The [owner check and SDK gate](check-layerkit.py) reads the matching 1A543a UIKit and LayerKit. UIKit imports 44 LayerKit symbols, including `.objc_class_name_LKLayer` (absolute external zero). Its `UIWindow initWithContentRect:` uses `initWithFrame:`. `UIView _createLayerWithFrame:` asks the view class for `layerClass`, then allocates and initializes the layer and sets its delegate and bounds. `+[UIView layerClass]` sends `class` to `LKLayer`. These are static observations of Apple code, not instructions executed during a full Sudoku launch.

The [guest provider](../../services/darwin-armv6-layer.c) supplies the default 44-byte `LKLayer : NSObject`. Initializing a view's frame stores an owned layer at `UIView+4`; the layer's delegate at byte 32 does not retain the view. Position and size at bytes 8 and 16 describe the untransformed frame and zero-origin bounds. Releasing the view clears the delegate and drops its retain. An image layer retains its detached CoreSurface contents at byte 24 until replacement, clearing or final layer release. An independently retained layer can therefore outlive its view. This does not grant display access, transactions or animation. The [SDK client](layer-sdk.c) changes its bounds and reads them through Sudoku's original `ZBBoardView bounds` IMP. Attempts to write the class or access work pixels without a loan fail. The gate also rejects the wrong dependency ordinal and incompatible LayerKit version. No Apple framework executable is mapped into the guest.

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

The [guest adapter](../../services/darwin-armv6-navigation.inc) lays out both buttons, draws their caller-supplied printable titles over window-local root content, and hit-tests surface-local SPDP coordinates at output scale. Buttons and alert sheets use the same Geist Regular glyphs as CoreGraphics without changing the application's graphics state or pen. No new native trap, grant or input reader is involved. This profile supports wholly contained, integral, untransformed views, full-window root drawing, up to 23 printable ASCII bytes per button title, styles 0/3 and `leftBack:NO`. It does not implement a navigation stack, animated transitions, general responder or touch routing, or UIKit button objects. The [QEMU check](check-navigation.py) tests titles, changed widths, pressed pixels, cancellation, both real delegate sends and teardown at 100% and 150%. Without a seat the bar can paint but cannot receive a click.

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
Mode `F` forks before submission and checks the child's exit status and both
corner pixels after `wait`. Child pixel writes (`W`) and extent reads (`E`)
fault the activation. The focused relaunch must still pass after both faults.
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

`CGContextSetFillColorWithColor` takes the components of a guest DeviceRGB
object and calls `CGContextSetFillColor` through the same ARM veneer used for
raw components. The context copies four binary32 values (R,G,B,A) through the
bounded ARM bus. The fill client releases the color before drawing a translucent
orange rectangle and checks that a null color cannot draw.
`CGContextFillRect` takes context in r0, x/y/width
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
one straight segment with optional close. `CGContextDrawPath` accepts all five
Quartz drawing modes. `CGContextStrokePath`, `CGContextFillPath` and
`CGContextEOFillPath` also consume the path. With either fill rule a lone
segment encloses no area. Its butt-capped stroke uses the default opaque black,
independent of fill color; retracing it on close does not blend it twice.
Begin discards the current path. Draw consumes it without resetting the width.
Each fresh context starts with no path and width one. The adapter accepts
finite binary32 path coordinates and positive widths up to 4096 points.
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

`CGContextSelectFont` maps `Arial` and `Space UI Sans` to [Geist Regular](../../assets/fonts/Geist-Regular.ttf),
and `Courier` and `Space Term Mono` to [Geist Mono Regular](../../assets/fonts/GeistMono-Regular.ttf).
Each face covers 95 printable ASCII characters at 64 samples per em, with its own
bearings and original TrueType advances. Regenerate `sans.z` and `mono.z` with
`python3 fixtures/arm1176-runner/export-faces.py --bake` (Pillow 11.3.0 wheel,
FreeType 2.13.3); normal builds need only Python's standard library. Both fonts
use the [SIL Open Font License](../../assets/fonts/Geist-OFL.txt). The profile accepts MacRoman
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

The [guest routines](rune.c) for `__maskrune` and `__tolower` use the same
read-only table even when the app imports only a function. The mask preserves
the requested bits, including a digit's numeric value. Negative inputs and
values above 255 have no classification and lowercase to themselves. The SDK
client checks EOF and `0x141` to distinguish this from truncation to a byte.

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

To exercise the original Sudoku window, select the two puzzle files in this order. The first board starts with a blank cell. **New Game** advances to the other file.

```sh
python3 scripts/pack-sci-image.py "$out/kernel.bin" "$out/sudoku.bin" \
  "20:$SUDOKU_APP" "21:$out/libsystem.bin" "45:$out/arm1176-v1.translator" \
  --bundle-resource puzzles/puzzle.txt --bundle-resource puzzles/puzzle1.txt
python3 fixtures/arm1176-runner/check-sudoku-window.py "$out/sudoku.bin" "$out/play" --solve
```

To reproduce MobileTerminal's launch and control cases, add `--mobileterminal /path/to/Terminal.app` to the `check-arm1176-macho.py` command above. Pass the same option to `check-objc1.py` for the isolated file-image guest, loupe override, trap control and the `ShellView` and `ShellKeyboard` methods. Supply the extracted v85 bundle with both original PNGs, not a rebuilt executable. The checks require no firmware or host shell access for the app.

Use `--mobileterminal-v69 /path/to/v69/Terminal.app` or `--mobileterminal-r73 /path/to/r73/Terminal.app` with `check-arm1176-macho.py` alone or alongside v85. Each bundle runs separately with the same selected ARM shell. After `exit 43` and relaunch, `stty size` must render `19 50` for v69 and `15 41` for r73 and v85, matching each executable's `forkpty` arguments. The releases are not redistributed.

[MobileTerminal r73](https://storage.googleapis.com/google-code-archive-downloads/v2/code.google.com/mobileterminal/Terminalr73.zip) calls `forkpty` at `0x33b8`. None of its 39 undefined symbols use ordinal 9, `libarmfp.dylib` (timestamp 1185821113, current and compatibility versions 0). Like R54, this identity satisfies the dependency without exporting either floating-point helper. A control changes only the timestamp to 1185821114 and requires refusal before entry despite 63 of 63 references resolving.

Add `--mobileterminal-v19 /path/to/v19/Terminal.app` for the original split editor. Its ObjC1 class and metaclass records use a 64-byte stride without categories or `__image_info`. The gate changes one padding byte in each section separately and requires refusal before entry. With the original executable it checks the startup `ls` diagnostic, clicks the editor, compares `hello` and `0 0` against scanout and revokes focus with Tab. Ctrl-Q exits 0 and the lower editor requires a fresh click on relaunch. This does not establish child reaping.

Use `--mobileterminal-r54 /path/to/R54/Terminal.app` for the white-on-black release. The gate checks the welcome line, Backspace correction, PTY size, unknown-command output and Tab revocation. R54's `libarmfp.dylib` timestamp 1185904369 selects no exported helpers. The loader rejects an unknown timestamp and a `___stderrp` import outside libSystem 94. The [stdio client](stdio-client.c) checks that the read-only pointer names the third `__sF` record and writes through it under the serial grant. The [Foundation client](files-sdk.m) checks that `NSStringFromSelector` returns an autoreleased copy of the ObjC1 selector name. These calls have independent tests because normal startup need not reach them.

Pass `--iphone-sdk "$IPHONE_SDK"` to `check-arm1176-macho.py` to compile the termination clients against the SDK's `stdlib.h` and `unistd.h` (verified with iPhoneOS 9.3 headers and an ARMv6 iOS 2.0 target). Without that option the same functions use freestanding declarations. No Apple runtime is linked into the translator. Neither the original app nor a snapshot of its code or data is redistributed here.
