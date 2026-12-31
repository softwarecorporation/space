# Space Architecture

The [original Windows PE32 continuation](docs/plans/2026-10-25-original-cross-os-execution.md)
adds an explicitly tagged 32-bit compatibility-mode CPU context alongside the
existing 64-bit context. Its PE/stdcall/heap/file/clock policy stays in private
personality libraries over the existing native owned address space and CPU
objects. User-mode import capsules only stop execution; native services run
after kernel-root restoration. No alternate mapping ledger or SCI privilege
bypass is added. Original application output and lifecycle evidence remain
separate from native CPU control fixtures.

The classic macOS continuation adds an explicit native low-address VM policy
over the same owned objects. Sparse supervisor hardware aliases permit original
low images without holes or payload rewriting; existing constructors keep their
bounds. Mach-O startup, FILE and libSystem-shaped policy stays in separately
imported private personality libraries. Its original assembler output is
verified independently of native VM/provider controls. General desktop launch
and foreign GUI frameworks remain unfinished. The Linux edge also requests the
explicit8192-page policy with its existing64-KiB minimum, admits bounded larger
BSS and copies only file-backed bytes into native zeroed pages. Linux time(2)
requires a native timer grant. The broader CLI continuation adds owned launch
vectors and Linux clock/select translation over the existing process state.
A private native execution-clock seam yields for a real IRQ only with the user
CPU stopped and preserves native IF/context state. It carries no Linux timeout
layout or foreign process policy. Kernel SCI export discovery excludes this
seam, supervisor relocation, classic Darwin and PE32 private helpers.


```
         ┌─────────────────────────────────────┐
         │              Space                   │
         │     operating system, component      │
         │     runtime, capability fabric       │
         └──────────────────┬──────────────────┘
                            │
         ┌──────────────────▼──────────────────┐
         │              SCI                     │
         │  Space Component Image format       │
         │  replaces ELF as native contract    │
         └──────────────────┬──────────────────┘
                            │
         ┌──────────────────▼──────────────────┐
         │          Inauguration                │
         │  compiler — the real OS contract     │
         │  generates authority, graphs, SCI   │
         └──────────────────┬──────────────────┘
                            │
         ┌──────────────────▼──────────────────┐
         │              .in                     │
         │  native language — describes         │
         │  components, capabilities, objects   │
         └──────────────────────────────────────┘
```

Each layer exists to make the layer above possible.

---

## Architectural priority and implementation boundary

Space is hypermodular: services own their state and communicate through explicit
component/interface/capability contracts. The nanokernel supplies minimal hardware
enforcement and execution/IPC mechanisms; the runtime, drivers, filesystem,
networking, compatibility personalities and desktop are separable service policy.
The current full boot root still links many of them together. Its subsystem list
below records the present image, not the intended trusted-core boundary.

The [desktop font checkpoint](docs/plans/2026-10-24-desktop-fonts.md) keeps raster
assets/rendering in that existing trusted display library. The
[vi checkpoint](docs/linux-vi-workload.md) adds private synchronous native VFS
readiness and bounded inline-file resizing, translated by the Linux edge. These
are explicitly denied raw SCI exports, not newly isolated Storage/TerminalSession
services. The [next terminal/GUI boundary](docs/terminal-gui-reference.md) preserves
component, capability, object and execution-graph ownership above the nanokernel.
The [native terminal continuation](docs/plans/2026-10-25-native-terminal-session.md)
now has separately owned raw queues and focused seat leases with actual keyboard
and lifetime checks. It is still private and kernel-linked; retained foreign
activation waits and interactive TUI/screen integration are active next work.

The end-to-end contract is `.in` declarations and code → generic Inauguration
Core IR/MIR/native emission → SCI plus available metadata → Space packaging and
loader validation → granted runtime objects/interfaces. The compiler describes
requirements; Space decides grants and deployment policy; hardware/runtime gates
must enforce what is claimed. No layer can stand in for another's evidence.
See [SCI schema](sci-schema.md) for artifact layouts and [AGENTS](AGENTS.md) for
contributor invariants. Keep assembly restricted to the hardware/ABI capsules the
language cannot express; generic compiler improvements must not absorb OS policy.

The original desktop follows a separate command model, layout policy,
compositor/display backend, input/seat routing and application/component boundary.
The shell provides tiled and floating windows and a searchable command bar.
Wayland and Budgie are optional sources of reusable infrastructure.
The kernel-linked prototype does not establish that these services are isolated.
See the [command desktop design](docs/plans/2026-10-19-command-desktop.md) and
[compositor/client contract](docs/compositor-client-split.md).

The immediate desktop priority is a real output/scale/text platform, including
multiple typefaces, before broader window-management features. The
[display/text architecture](docs/plans/2026-10-19-display-text-architecture.md)
defines the destination and evidence gates. The
[three-repository plan](docs/plans/2026-10-19-three-repository-architecture.md)
relates this work to Subspace's bounded embedded runtime and Inauguration's
general compiler contract without merging their artifact or policy boundaries.

```mermaid
sequenceDiagram
    participant Src as .in Component Source
    participant In as Inauguration Compiler
    participant Pkg as Space Packager / SCI v2
    participant Ldr as Space Loader & Dynamic Linker
    participant Dom as Nanokernel Domain & Page Tables

    Src->>In: capability / import / export / schema declarations
    In->>Pkg: Machine code + .component-metadata.json
    Pkg->>Ldr: SCI v2 binary (0x5343490000000001, req_caps, imports/exports)
    Ldr->>Ldr: Verify magic, bounds, req_caps ⊆ grant_mask
    Ldr->>Ldr: Resolve imports against kernel/libspace symbol registry
    alt Unresolved import or excessive capability request
        Ldr-->>Dom: Refuse load before entry (clean teardown)
    else Validated CPL3 SCI Guest
        Ldr->>Dom: domain_create_user() (exclusive U=1 4KiB pages, no identity clone)
        Dom->>Dom: domain_enter_user() via iretq (CPL3, TSS RSP0 trap return)
    end
```

```mermaid
flowchart TB
    subgraph CPL3["CPL3 User Domains (Hardware Isolated via Page Tables)"]
        Guest["SCI User Guest (e.g. test.sci, demo_spdp_client.sci)\nExclusive PML4, U=1 Image/Stack/Ring Pages"]
    end

    subgraph Shared["Explicit Cross-Domain IPC"]
        Ring["SPDP 32-Byte Message Ring & Shared Pixel Pages"]
    end

    subgraph CPL0["CPL0 Central Nanokernel Hub & 6 Spoke Metro Lines (Shared 4 GiB Identity Map)"]
        Trap["Syscall (int 0x80 / syscall) & Trap Entry\nSwitches to kernel_cr3, checks cap-check(domain)"]
        CPU["CPU, MSR, Feature/RNG & Bulk Memory Intrinsics (cpu.in)\ncr3-read / cr3-write / ltr / rdmsr / wrmsr64 / cpuid / rdrand64 / mem-fill8 / mem-copy8 / mem-fill64 / mem-copy64"]
        Disp["Desktop Metro Line (desktop-hub.in)\n• display.in (Compositor & Damage)\n• display-output.in (Mode & Scale Transactions)\n• display-text.in + font.in (16x16 AA Dual Typefaces & UTF-8)\n• display-layout.in + display-commandbar.in\n• display-utilities.in + display-terminal.in + display-seat.in + display-spdp.in"]
        Pers["Personalities Metro Line (personality-hub.in)\nforeign-exec.in / linux.in / darwin.in / windows.in / posix.in"]
        Drivers["Storage, Net, Runtime & Diagnostics Metro Lines\nstorage-hub.in / net-hub.in / runtime-hub.in / diagnostics-hub.in"]
    end

    Guest -->|"int 0x80 / syscall"| Trap
    Guest <-->|"Shared Page Ring"| Ring
    Ring <--> Disp
    Trap --> CPU
    Trap --> Disp
    Trap --> Pers
    Trap --> Drivers
```

## .in

.in is the native language. It describes components, capabilities, objects,
effects, and execution graphs as language-level concepts, not runtime
annotations.

```in
component KernelRoot {
  target "x86_64-unknown-none"
  deterministic true
  checkpoint none

  export boot: BootEntry
  capability serial: DebugConsole(write)
  capability memory: PhysicalMemory(discover, map)
}
```

The compiler extracts capability manifests, object schemas, and execution
graphs from these declarations and emits them into the SCI artifact.

---

## Inauguration

Inauguration is the compiler. It lowers `.in` source through a frontend
(parser, typechecker, verifier) into Core IR, runs analysis passes
(capability graph, execution graph, object schema, effect tracking,
determinism), and emits SCI artifacts containing machine code plus
metadata manifests.

Multi-language support: Rust, Go, Swift, C, and other frontends all
lower into the same Core IR, so capability analysis and SCI emission
work across languages.

---

## SCI (Space Component Image)

SCI is the native binary contract — not ELF. An SCI artifact contains:

- Code sections (x86_64 machine code)
- Capability manifest (declared authority)
- Object schema manifest (struct definitions)
- Import/export table
- Provenance (compiler version, source hash)

The loader compares a component's self-declared capability bitmask to a
kernel grant constant (packed SCI) or `SCI-GUEST-GRANTS` (file SCI) and
denies a superset. That is not hardware isolation. Syscalls consult
`cap-check` against the current domain's minted cap index; mint/revoke
from userspace return `-1`.

Components are also dynamically linked: SCI v2 artifacts carry export and
import symbol tables. Shared libraries (e.g. `components/guests/libspace.in`, boot
kind `BOOT-IMAGE-LIB`) register their symbols with the loader at boot; a
component's imports are resolved by name and its call sites patched before
the entry point runs, and an import with no registered provider denies the
load. The nanokernel participates in the same registry: the boot emitter
appends a kernel export table (its address recorded in the boot header at
`[40..48]`) so components bind kernel services directly, and every
successfully loaded module registers its own exports, so later modules can
bind to earlier ones (chained dynamic modules, boot kind 8). Preinstalled
dynamic apps (`calc`, `notes`, `hd`, `sysmon`, `bench`, `files`, `clock`,
`sum`, `man`, `sysinfo`, `grep`, `wc`, `tree`, `diff`, and `desktop`, boot
kinds 9–13, 15–19, and 49–53) ride in the boot image and load on demand via
the shell's `runapp` command (or `desktop <mode>` for the SCI v2 desktop
shells). Two root variants build from the same components: the full standard
image and a minimal core-only image (`kernel-root-minimal.in`). The full shell retains optional
hardware/personality/desktop commands and integration proofs. Both profiles use
`components/shell/shell-common.in` for serial history, path/pipeline handling and the
native app registry/launcher; `shell-minimal.in` exposes only implemented core
commands. Minimal imports CPU/domain/channel/scheduler/syscall contracts and
RAM SpaciousFS, but no desktop, network or foreign personality implementations.
Its explicit unavailable block-transport binding returns ENODEV for device I/O;
RAM filesystem operations remain real. Protocol definitions used by shared SCI
validation do not instantiate input/display devices. This is a build-profile
boundary, not new runtime separation or protection. Full contract
in [`sci-schema.md`](sci-schema.md).

---

## Current boot root and nanokernel scaffolding

The nanokernel (`kernel-root.in`) is the root component. It runs in
long mode after the boot trampoline (`boot/multiboot.asm`) enters
x86_64. The present root links the following mechanisms and services; this is
an implementation inventory, not a mandate to retain all services in the
nanokernel:

- **Serial console** — COM1 UART output and interactive shell
- **Physical memory discovery** — Multiboot1 memory map parsing
- **Virtual memory** — 4 KiB page table walking and mapping
- **Object graph** — arena-allocated objects with checkpoint/restore
- **Capability table** — mint and track authority per realm
- **Interrupts** — IDT, 8259 PIC, PIT timer, exception handlers.
  In the standard shell, `divcheck` verifies that scalar division by zero
  returns 1 from the compiled function and the prompt resumes. `divzero`
  executes an unchecked x86 `DIV` in the trampoline. It must report vector 0
  and halt the VM. `fault` reads the first address beyond the 4 GiB identity
  map and must report vector 14 with CR2 set to `0x100000000`. Run each
  fatal probe in a separate disposable guest.
- **Component supervisor** — validates and activates components
- **Cooperative scheduler** — M:N threading with ctxsw, blocking, yield
- **Preemptive scheduler** — timer-driven context switching during boot only:
  `kernel-entry` calls `preempt-stop` before `shell`, so after boot nothing is
  preempted and runtime display/input threads no longer run
- **Typed channels** — CSP-style ring buffers with blocking send/recv
- **Cross-domain channels** — shared-page IPC between memory domains
- **Memory domains** — SCI guests get exclusive CPL3 user page tables; kernel-linked services still clone the 4 GiB identity map at CPL0 (not a security boundary)
- **SCI loader** — loads and validates external component images
- **e1000 NIC driver** — MMIO register access, TX/RX rings, ARP, UDP
- **Seeded repeatability check** — `det` compares two xorshift64 sums for seed 42. It does not test scheduling or system-wide determinism.
- **NVMe storage** — PCIe NVMe controller driver with admin/I/O queues
- **Flat filesystem** — superblock + file table + data area on NVMe disk
- **Process abstraction** — process table with lifecycle (spawn, exit, wait, kill)
- **Syscall interface** — int 0x80 trap with DPL=3, dispatch table, core syscalls
- **Linux personality** — POSIX syscall translation layer (Phase 5)
- **USB xHCI** — host controller + HID keyboard driver
- **VBE framebuffer** — Bochs VBE graphics mode, drawing primitives, bitmap font
- **PS/2 input** — the packaged desktop takes IRQ1 and IRQ12 for its session;
  the shell and standalone input proofs poll outside it
- **Compositor** — Wayland-style window manager with desktop rendering

---

## Memory Domains

Domains are separate page-table trees. Two regimes exist today:

- Domain 0 is the kernel domain. After boot the live kernel PML4 is relocated
  off physical `0x1000` onto a heap frame using Inauguration's `cr3-write` and
  `mem-copy64` intrinsics directly; `boot/multiboot.asm` no longer defines or
  publishes `cr3_read`, `cr3_write`, `cpu_random_word`, or `comp_invoke_stub`,
  so low-memory slots `0x4058`/`0x4060`/`0x4080` remain unused. The runtime
  publishes `runtime_abort` at `0x4158`.
  Kernel code reads the root from domain zero instead of a second slot at
  `0x40B8`. Trap entry still needs `kernel_cr3` in the trampoline before it
  can access the domain table. `leave_user` is internal to that trampoline.
- **Kernel-linked components** (personalities, shell, runtime components via
  `domain_create()`) still run at CPL0 inside a copy of the kernel's four
  page directories — the trampoline's 4 GiB identity map (`P|W|PS`, no NX).
  Extra SCI image/heap/shared mappings are additive. A kernel-linked
  component can still read kernel globals at the writable-data address
  in the boot header and reach MMIO.
- **SCI user guests** (`sci-load`, `sci-load-file`) use
  `domain_create_user()`: an empty PML4 with only trampoline, IDT, TSS RSP0
  stack, and exclusive `U=1` 4 KiB image/stub/stack pages — no identity
  clone, kernel globals unmapped. The GDT carries DPL3 segments and a TSS;
  `domain_enter_user()` enters at CPL3 via `iretq` on TSS RSP0, and
  timer/syscall/exception stubs switch back to `kernel_cr3`.
- **Darwin `darwinmach` fixture** reuses the exclusive page tables with one
  RX Mach-O page and one private RW/NX stack. Its `SYSCALL` gate switches to
  the kernel stack and CR3 before invoking the activation's callback and uses
  `iretq` to resume at CPL3. Mach names, BSD errno and filesystem policy live
  in the personality, not the gate. [Scope and checks](docs/personalities.md#darwin-user-mode-message-and-filesystem-fixture).
- **Linked Darwin console programs** use the same synchronous CPL3 entry,
  with private Mach-O segment pages and separate read/execute user-library
  pages for startup/stdio, CoreGraphics and Foundation rectangle functions,
  and static Objective-C message dispatch. App methods execute as guest
  code; their addresses and receivers are not kernel capabilities. The
  kernel-linked personality validates and binds the executable before entry;
  the CPU gate saves/restores x87/SSE state. An activation with libSystem and
  only worker-compatible providers can start one additional CPL3 context with
  its own stack and register state. The loader checks all mapped providers,
  including framework re-exports. ApplicationServices can share immutable AX
  values across those contexts without granting accessibility access.
  Both contexts share the activation's page table, grants and teardown. IRQ0
  can switch between guest contexts; it never runs a Block in the kernel.
  [Domain code](components/core/domain.in) initializes both floating-point
  records, filters syscall return flags and decides whether to resume, finish
  or park. It replaces the saved trap frame only when switching contexts.
  The [trampoline](boot/multiboot.asm) consumes the 64-byte activation header
  and handles register, stack and page-table transitions. It does not read
  the scheduler's private state. Each `UserActivation` keeps its own timer
  budget and worker state outside that header. Repeated wakes coalesce into
  one permit. The first park consumes it; the next waits for another wake.
  A synchronous helper instead suspends the caller inside its syscall. The
  gate saves one outer continuation on the supervisor stack and enters a
  separate user domain with its own register state and no inherited cap.
  The Darwin personality owns [helper selection and I/O](sci-schema.md#mac-helper-execution).
  A linked guest with a system-clock send right can receive PIT ticks without
  starting a worker. The protected return frame enables IRQ0; the existing
  timer gate resumes the same context when there is no runnable peer. The
  next activation starts with this flag clear.
  Bounded counting semaphores and receive rights belong to that activation's
  Darwin namespace. The ARM adapter copies registered ports into its own guest
  address space, not a kernel buffer exposed to the guest. A semaphore wait
  that would park another thread is refused: an ARM thread is not a Space
  scheduler task. [ARM startup and proof boundary](fixtures/arm1176-runner/README.md#mach-initialization-activation-rights-and-page-geometry).
  The shell can run one packaged
  [macOS console utility](docs/personalities.md#running-a-linked-macos-console-executable)
  and clients of individual Apple framework APIs, including `NSApplication`'s
  singleton and delegate, and the AXValue wrappers for points, sizes and rectangles.
  Retaining a guest value is local memory management, not an accessibility grant.
  The loader supplies activation-private object memory and a bounded RW/NX heap.
  For Darwin's split Objective-C instance arena the loader selects a size
  understood by every selected reader and publishes its bounds read-only.
  [INS2](sci-schema.md) changes private storage capacity, not process authority.
  LibSystem's default C locale is shared read-only, non-executable guest data;
  SDK character predicates read it directly without a kernel call.
  CoreFoundation reads compiler-emitted string literals in guest memory and owns
  their UTF-8 conversion cache; neither string conversion nor message dispatch
  crosses into Space through a syscall on the successful path.
  The optional JavaScriptCore adapter evaluates scripts in the guest using
  a pinned MicroQuickJS interpreter. Its C API and `JSContext` methods share
  the same interpreter and per-activation memory; there is no host JS service.
  QuartzCore's transition descriptors live in that activation's Objective-C
  object arena. Setting a descriptor's properties does not present pixels or
  acquire compositor authority.
  AppKit view frames and WebKit's legacy WebView delegate slots also live
  in guest objects. They do not allocate compositor surfaces, render web
  content or subscribe the delegate to Space input.
  AppKit's classic ICNS reader opens files through guest descriptors, decodes
  one 16×16 representation at CPL3 and returns its TIFF bytes through NSData.
  Reading client pixels does not give that process a display surface.
  The Darwin binder resolves a bundled Mach-O dylib by its import ordinal
  and export trie. One binder processes classic fixups for both executables
  and dylibs, using the importing image's own ordinals. Dylib code stays
  immutable. Private non-executable data holds its bound pointers. A GOT in
  `__DATA_CONST` maps read-only; older linkers place their import pointers
  in writable `__DATA`. Both are freshly bound on each launch.
  Guest libobjc reads the selected dylib's immutable Mach header to check
  its receiver and selector addresses, using the same segment walk as for
  the executable. Class lookup searches the static class lists of both
  images without a kernel registry. The kernel does not dispatch messages
  or invoke Objective-C startup methods.
  Dylib code runs in the importing guest's domain; loading it does not activate
  an SCI service or register a kernel export.
  IOKit's queue consumer reads and advances a ring in the guest's own memory.
  It does not enumerate hardware, subscribe to global input, or add kernel IPC.
  The optional libbz2 reader decompresses in the guest and reads through its
  libSystem stream. The kernel maps bounded library code and private memory;
  it does not parse compressed data or grant access to host files.
  Darwin exception unwinding also runs in the guest. The standalone libunwind
  provider reads guest frame tables and restores guest registers. The language
  personality chooses the cleanup or catch; no Space exception service is involved.
  The Objective-C handler shares the unwinder's RX image but binds only through
  libobjc. Its exception objects, catch stack and retain/release calls stay in
  the throwing activation; the kernel never follows an exception chain.
  The read-only XAR library follows the same boundary. Decompression, XML
  parsing and table-of-contents checksum verification run in guest user mode;
  the Darwin personality supplies the selected immutable bundle files. Its
  linked BSD file interface also owns a bounded, RAM-only `/tmp`, cleared on
  exit. A guest can change a scratch file's permissions for future opens;
  it cannot change a packaged file or grant execution. Neither namespace
  routes to the persistent Space VFS.
  Foundation reads XML files through that guest file interface. Its optional
  Expat parser receives bytes, not paths or capabilities; Foundation owns the
  document, element and attribute objects. Neither requires kernel XML code.
  A linked guest can create a Darwin pipe. Its descriptor numbers select only
  its own endpoints; Foundation and libSystem use the same Darwin ring buffer.
  Teardown closes the endpoints even when the guest leaves them open.
  Darwin `getpid` identifies a linked guest launch, not its reused memory
  domain or the shell task. It does not create a scheduler task or grant
  access to other launches.
  libSystem, not the kernel, allocates buffers and manages copied C Blocks.
  The linked personality can loan a negotiated AppKit activation nine zeroed
  RW/NX pages: one for allocator metadata and eight for general malloc payload.
  It unmaps and returns the frames on exit. Linking does not supply an AppKit
  or UIKit window lifecycle or display authority.
- **Cross-ISA execution** is optional, not a new native kernel interface. The
  [static ARMv6 path](docs/personalities.md#crossing-a-cpu-boundary-without-a-guest-os)
  interprets checked A32 instruction bytes and returns a trap or fault to the
  personality. Only the personality translates a guest OS call. This prototype
  is kernel-linked and does not grant guest instructions host memory access.
- `domain_switch()` changes CR3. `domain_map()` installs a mapping.
  Shared pages are for IPC, not isolation.

- **Shell apps** (`runapp`) and runtime display/input components load
  through `sci-load-runtime-component`, which calls `domain_create()`: they
  run at CPL0 inside the identity-map clone, like kernel-linked services.

The `runapp` scoped allocation
abort terminates the activation and returns failure to the shell. Ordinary
synchronous activations release explicitly owned clone/backing resources;
retained GUI and asynchronous instances keep their own lifetime. See the
[native lifecycle contract](docs/native-runtime-lifecycle.md). New prepared user entry is
strict CPL3/IOPL0, supports resumable SYSCALL and INT80, and recovers only
CPU-confirmed user exceptions. Legacy user SCI entry retains IOPL3. See the
[runtime failure and syscall contract](docs/runtime-failure.md) for ownership,
frame offsets and executable checks.

Kernel-linked services and trusted CPL0 apps lack memory isolation.

---

## Components

Components are registered as objects in the graph with a name, entry
address, and required capabilities. The supervisor checks required
caps against the realm's grants before invoking the entry point.

The SCI loader extends this to external components: it reads a binary
manifest from memory, validates capabilities, creates a domain, maps
the component image, and transfers control.

The [desktop graph](docs/desktop-shells.md) reads a bounded projection of
published SCI objects. The supervisor follows each active nonzero domain's
capability target and checks the component's domain back-reference. Only the
object currently in the root realm's `ref1` has an incoming realm link.
Publication copies up to 31 name bytes and records the loaded state. Entry
and return paths track execution separately from grants, thread IDs and exit
codes. Neither a domain binding nor a running entry proves isolation.

The loader binds this view only while the root launches the packaged desktop.
`component-graph-read` rechecks the root's `cap-graph` against the realm and
the caller's current slot against that running desktop object on every read.
It returns only the domain bound, object IDs, state or one printable name byte
at a time. Denial returns `-1` even for the bound. The supervisor copies these
fields into the viewer's private [draw mailbox](protocol/window.in) before
entering CPL3. Neither the desktop nor the viewer receives a graph or channel
grant. This check governs the query, not arbitrary CPL0 code.

---

## Capabilities

Capability slots are 16 bytes: `[target_object_ptr][rights]`. The
kernel mints capabilities into a root table. Each domain records a cap
index; `sys-write` / `sys-read` require `cap-serial`, channel syscalls
require `cap-graph`. A caller in a user domain may use these two only through
the shared page mapped in that domain: the buffer must lie inside it, and a
caller whose domain has no shared page is refused as well. Either refusal
returns `-1` and reads or writes nothing, because the kernel reaches the page
through its own mapping and must never touch one the caller does not have.
`sys-cap-mint` / `sys-cap-revoke` always return `-1`.
`sys-cap-check` may only query the caller's current cap and compares both the
requested target and rights. The trusted foreign-file path checks the storage
realm as its target. Component-level `cap-require` is still an ambient mask
check. Channel syscalls also check the handle's domain and grant slot.

The full x86 PC build keeps a supervisor-owned `SystemAlert(play)` capability
(internal right `512`) targeting the alert endpoint. The linked Darwin launcher
can lend the operation to one activation; it clears the domain binding on both
exit and fault. Neither loading AppKit nor a serial capability conveys that
loan. The current [PC speaker driver](components/devices/pc-speaker.in) runs at CPL0,
not in an isolated SCI. The [device test](fixtures/darwin-beep/) exercises the
actual CPL3 request, including silence after the grant is withdrawn.

| Bit | Capability |
|-----|-----------|
| 1   | serial    |
| 2   | timer     |
| 4   | memory    |
| 8   | graph     |

The loader rule: a component may only activate if its declared
authority is a subset of the grant mask for that load path. Bits are
metadata plus syscall gates; they do not stop CPL0 `inb`/`outb`.

---

## Objects

Ordinary objects occupy 32 bytes (`[id][type_tag][ref0][ref1]`) in a dedicated
arena. Component records use 56 bytes padded to 64. Both share a sequence of
IDs that never rewinds during a boot, even when an arena address is reused.

The standard shell's `snapshot` keeps the latest two versions of the
[object arena](components/core/object.in) in RAM. Saving the same bytes
and capability count as the latest version returns its version number.
`restore` loads the latest version and `restore previous` loads its predecessor.
Neither moves the history head. The next distinct save replaces the oldest
version. Restore refuses a missing version or a changed capability count;
it never rewrites capability slots or undoes revocations.

These checkpoints contain live addresses. They expire at reboot and do not
roll back devices, running processes or [SpaciousFS](docs/spaciousfs.md).
Run `bash scripts/check-qemu-shell.sh` to exercise restore and refusal paths.

---

## Channels

In-address-space channels are bounded FIFO rings. Cooperative and timer-driven
kernel tasks block on full sends and empty receives. Each transfer wakes the
oldest opposite waiter. A wakeup does not reserve a slot. On one CPU the
scheduler and channel protect registration and ring updates by saving and
masking interrupts. `irq-save` reads `runtime_rflags` through `0x4198` and
disables interrupts. `irq-restore` re-enables them only if they were enabled.
`0x4170` remains the CPU entropy callback.

Close discards the ring and cancels pending operations, including tasks woken
but not resumed. Send returns 0 on success. Cancellation and attempts to block
without a schedulable task or with interrupts already masked return -1. For
receive, -1 is also a possible payload. Raw handles must not be used again
after close. Cross-domain shared-page channels use a separate protocol.

Only kernel callers use ring addresses. Syscalls 5–8 create, send, receive
and close channels by opaque ID. Up to 128 can be live at once. Creation
returns 0 on refusal. Other calls return -1 for a stale ID, a different
domain or grant, or a missing graph right. Close, grant revocation and
domain teardown cancel pending operations. The kernel can reuse the ring
and table slot, but never the ID within a boot.

---

## Syscall Interface

Native programs request kernel services via `int 0x80`. The assembly stub
saves 15 GP registers and passes the 120-byte [SavedRegisters](components/core/syscall.in)
frame to `syscall-dispatch`. Trusted foreign fixtures use the same register
layout. CPL3 `SYSCALL` uses a separate 72-byte [UserSyscallFrame](components/core/domain.in).
Native SCI entry uses the first four words of the 64-byte `UserEntryHeader`.
The syscall trampoline also reads the handler, flags and active SIMD state.
Timer-switched kernel tasks and user workers share `SavedRegisters` followed
by a 40-byte `InterruptReturnFrame` with different segment selectors.
Cooperative threads use a separate `ThreadStartFrame`: six callee-saved
registers, the entry address and the return address for `thr-exit`.
The native dispatch function
reads the syscall number from RAX and arguments from RDI, RSI, RDX,
then writes the return value back into the RAX slot for `iretq` to
deliver to the caller. The IDT entry for vector 0x80 has DPL=3, so
user-mode code can invoke it directly.

Native Space syscalls (0-4): write, read, exit, yield, getpid. `yield`
returns `-1`: the trap path has no scheduler to switch to (see the
preemptive-scheduler limit above).

---

## Application Surface

Apps are SCI v2 dynamic modules compiled from `.in` and run on demand from
the shell with `runapp <app> [args]`. Each app gets its own page-table domain,
but that domain is a CPL0 clone of the kernel identity map: an app can read
and write kernel memory and is not isolated. Authority is declared per app
and checked by the loader before entry against a per-app constant in the
shell: grant bit 0 is the serial console, bit 1 adds filesystem read/write.
After load, the grant is checked again only by `int 0x80` syscalls that call
`cap-require` (serial read/write, channel calls). Imports bind directly to
kernel exports and run at CPL0 without a capability check, so a declared grant
does not limit what an app's bound calls can do.

Two shared libraries provide code without authority. libspace (boot-image
kind 7, linked at `0x3F000000`) supplies C-library-style utilities. appapi
(kind 14, linked at `0x3E000000`) is the versioned application platform
contract, APP-API v1: `api-version`, argument access, heap discovery, and
console formatting. Its text maps read-execute into every importing domain;
it imports nothing and holds no grants, so it cannot escalate.

Every app receives a cap-info page at entry (APP-API v1 layout):

| Offset | Field |
|--------|-------|
| +0 | granted capability bitmask |
| +16/+24 | component heap base / size (2 MiB) |
| +32 | shared page |
| +40 | domain id |
| +48/+56 | console width / height |
| +64 | args string pointer from `runapp <app> <args>` |

Preinstalled apps (boot-image kinds 9–13, 15–19, and 50–53 packed into both
`standard.bin` and `minimal.bin`; kind 49 packed into `standard.bin`):

| Kind | App | Purpose | Grants |
|------|-----|---------|--------|
| 9 | calc | arithmetic evaluator | serial |
| 10 | notes | full-screen text editor (`notes.txt`) | serial+fs |
| 11 | hd | hex dump a file | serial+fs |
| 12 | sysmon | live kernel/domain/memory monitor | serial |
| 13 | bench | deterministic prime benchmark | serial |
| 15 | files | filesystem round trip + directory listing | serial+fs |
| 16 | clock | CMOS RTC date/time and uptime | serial |
| 17 | sum | CRC-32 / FNV-1a checksums | serial+fs |
| 18 | man | the platform manual, printed as an app | serial |
| 19 | sysinfo | shows its own capability grants | serial |
| 49 | desktop | Orbit and Alpenglowed desktop host (`standard.bin`) | serial+fs |
| 50 | grep | substring line search in SpaciousFS files | serial+fs |
| 51 | wc | line, word, byte, and longest-line counts (`components/text/text-count.in`) | serial+fs |
| 52 | tree | recursive SpaciousFS directory tree listing | serial+fs |
| 53 | diff | line-by-line comparison of two SpaciousFS files | serial+fs |
| 54–66 | [window clients](sci-schema.md#desktop-window-images) | Calculator, Base Converter, Clocks, Calendar, Reader, Component Graph, Hex Inspector, System Monitor, Tasks, Settings, Terminal frontend, Files and Text Editor in separate CPL3 domains (`standard.bin`) | memory+display |

`scripts/check-image-variants.sh` boots both images and drives every CLI app,
pinning deterministic outputs (prime count 9592, checksums, counts, diffs,
grant masks). `scripts/check-desktop-shells.py` verifies `app-desktop.sci` in
both Orbit and Alpenglowed modes, including live shell switching and all 13
native windowed apps; see [`docs/desktop-shells.md`](docs/desktop-shells.md).

---

## Linux Personality

The Linux personality (`components/personalities/linux.in`) is **kernel-linked**. It
translates Linux x86_64 syscall numbers into Space kernel primitives.
`linux-init` may `domain-switch` into a POSIX helper domain, but the
translator is the same boot image as the nanokernel, not an isolated
microservice.

`linuxsyscall` and `windowspe` use `components/personalities/foreign-console.in` for one
fixed CPL3 console image per boot. Both use an RX image page and a private
RW/NX stack. The PE personality also maps an RX page of Microsoft x64
adapters. The common trap checks serial authority on every transfer. Reads
also require explicit input permission. The runner clears the stack and
removes the grant before reuse.
The generic ELF, file and local-stream demos still enter trusted code at CPL0.

The [Linux console boot profile](docs/personalities.md#linux-console-boot-profile)
uses minimal startup and a kernel-linked personality to map a static ELF
into a CPL3 domain. It shares serial transfers and grant teardown with the
desktop fixtures. Neither the minimal shell nor the desktop auto-runs ELF.

Implemented POSIX syscalls:

| Linux # | Syscall    | Space mapping                          |
|---------|-----------|----------------------------------------|
| 0       | read      | serial (fd 0) or filesystem (fd 3+)    |
| 1       | write     | serial (fd 1/2) or filesystem (fd 3+)  |
| 2       | open      | fs_find / fs_write_file + FD table     |
| 3       | close     | FD table entry clear                   |
| 4       | stat      | fs_find + stat struct fill             |
| 5       | fstat     | FD table lookup + stat struct fill     |
| 8       | lseek     | FD table offset update                 |
| 9       | mmap      | kernel heap alloc + optional file map  |
| 11      | munmap    | no-op (bump heap)                      |
| 12      | brk       | program break tracking                 |
| 39      | getpid    | current_task                           |
| 57      | fork      | proc_create (simplified)               |
| 59      | execve    | load SCI/ELF image from volume or spaciousfs |
| 60      | exit      | halt                                   |
| 61      | wait4     | proc_wait                              |
| 62      | kill      | proc_kill                              |
| 79      | getcwd    | linux_cwd                              |
| 80      | chdir     | linux_cwd update                       |

The FD table maps Linux file descriptors to Space filesystem entries.
fds 0-2 are pre-opened std streams (serial console); fds 3+ are open
files on the Space filesystem.

---

## Framebuffer

The kernel-linked display prefers `components/devices/virtio-gpu.in` on stock
QEMU (`-vga none -device virtio-gpu-pci`). It probes PCI 1af4:1050 on bus 0,
function 0, negotiates VERSION_1 and polls one split control queue. Scanout 0
uses a fixed 1920×1080 BGRX resource. The guest CPU draws the pixels. No
host plugin, virgl, 3D commands or hardware cursor are involved.

The kernel retains the queue and contiguous backing in its identity-mapped
heap for the boot. MMIO must fit below 4 GiB. Initialization failure resets
the configured device. The display then tries SVGA II and finally Bochs VBE
(ports 0x1CE/0x1CF, VGA BAR0).
After a transfer or flush failure, presentation stops rather than reusing a
possibly outstanding descriptor. The standalone display SCI stays VGA-only.

On QEMU `-vga vmware`, [SVGA II](components/devices/svga.in) owns a 64 KiB
legacy FIFO and maps 1920×1080 BGRX VRAM. The trusted SCI desktop can ask
`fb-draw-fill` to draw an opaque rectangle on the active surface. The adapter
checks the target and bounds, verifies the mode with an X-byte probe, and
waits for SYNC, idle and FIFO consumption before returning success. CPU
text and blending can then read or overwrite those pixels. A missing fill
capability or inactive target leaves drawing to the CPU. On FIFO failure the
adapter disables fills, resets the FIFO and uses UPDATE for CPU writes. If
presentation cannot recover, it stops. RECT_FILL is a virtual device drawing
command. UPDATE and VirtIO transfers only present pixels. None establishes
host hardware acceleration.

Classic sends the clipped damage rectangle including the old and new cursor
footprints when the pointer moves. The SCI shell repaints the active surface
and presents after its optional cursor. SVGA II updates the full SCI frame.
On VirtIO, Classic's inactive backbuffer stores the previous SCI frame.
After the first full transfer the
display compares pixel pairs and transfers and flushes only their changed
bounding box. This limits device traffic, not CPU rendering. The trusted SCI
shell still has direct pixel access; this is not an isolation boundary.

Run `python3 scripts/check-virtio-gpu.py --in "$IN" --image "$BUILD_DIR/standard.bin" --out-dir "$BUILD_DIR/gpu"`
after the image gate. `--in` adds a separate SCI probe for target and bounds
denials, CPU/device ordering and FIFO wrap. The standard image gate checks
VirtIO trace events, consumed SVGA II FIFO
packets, pixel-exact color bars, stopped FIFO recovery, cursor restoration,
dragged windows, both SCI pointer modes and matching VGA screendumps.

Darwin's [display metadata grant](docs/compositor-client-split.md#display-metadata-before-a-window-exists)
can expose the display owner's logical work rectangle to one activation before
it owns a window. It does not map the framebuffer or confer presentation or seat authority.

The compositor and SCI v2 desktop share the [desktop TrueType profile](docs/plans/2026-10-19-display-text-architecture.md#desktop-truetype-profile).
The shell decodes its own strings and imports scalar glyph measurement and drawing.
The kernel-linked renderer owns the embedded font and coverage cache. `font.in`
retains bitmap fallback for the compositor. This is not a separate font service.

---

## Compositor

The compositor is also in `components/display/display.in` (not a separate stub file).
It manages windows and paints the framebuffer:

- **Damage-rect compositing** — only the pending damage rect is recomposed into
  the backbuffer (background + intersecting windows, bottom-up) and blitted;
  the cursor is reconciled on the real framebuffer. Event handlers accumulate
  damage instead of forcing full-screen redraws. Measured on M3 TCG: 19 fps
  eager full-screen → 38 fps damage-rect for a moving-window workload
  (`scripts/check-desktop-damage.sh`).
- **Window management** — create, focus, drag, resize, z-order; resize-corner
  grip; taskbar window buttons with overflow clamp.
- **Per-window translucency** — windows carry an alpha byte; translucent
  windows render into a per-window surface and blend over the composed desktop
  (Utilities uses alpha 238 to preserve text contrast).
- **Native controls** — `components/ui-tokens.in` supplies RGB values and logical
  sizes without runtime imports. `components/display/display-controls.in` draws bounded
  labels, grouped properties and window controls into the current clipped
  surface. Utilities reads the current output dimensions and scale. The shell
  owns input and focus; sharing tokens grants no access to another surface.
- **Dual terminals** — role TERMINAL with scrollback ring + fetch mode
- **Title bars / taskbar / top bar** — decorations and focus chrome
- **Mouse cursor** — arrow with backbuffer restore
- **Input** — real PS/2 keyboard+mouse (`components/devices/mouse.in`); USB HID still
  stubbed in-kernel (`components/devices/usb.in`), full xHCI lives in SCI `input.in`

Shell command `desktop` runs `comp-run` until ESC (serial or PS/2). The SPDP
surface pipeline (`dsp-*` in the same file) is exercised by the `dsp demo`
command (`scripts/check-spdp-composite.sh`); the compositor/client split is
designed in `docs/compositor-client-split.md`.

---

## Current Status

### Verified Today
- Nanokernel enters x86_64 long mode under QEMU.
- The maintained checks verify the serial shell, in-kernel SCI loader
  self-test, Linux-personality demo, VFS, time service, network traffic,
  component deny policy, and external display/input SCI components.
- SCI metadata-sidecar validation passes.
- Display and input SCI components boot in separate (still identity-mapped,
  CPL0) domains under an automated QEMU check.

### Component Transition
- Storage, network, and POSIX source has moved into `components/`, with
  kernel-side transition wrappers.
- Volume SCI mounts a 256-block SpaciousFS image at NVMe LBA 65536 under QEMU.
  The loader writes newly allocated blocks before publishing their inode pointers.
  The [interruption check](scripts/check-volume-interrupt.py) kills QEMU during
  inline-to-block promotion. Restart returns the old bytes before the inode write
  and the complete new bytes afterward. Mount [checks block ownership](docs/spaciousfs.md#volume-recovery)
  and reclaims stranded allocations. This does not guarantee atomic multi-block
  overwrites or durability through device cache loss.
- Network has a passing component RPC/pcap check. POSIX dispatch runs through a
  component service thread.
- Display/compositor/fb are kernel-linked via `components/display/display.in`.
  Optional SCI display/input still load on full runtime images.
- SCI allow and deny paths are proven with per-image grants.
- The full SpaciousFS Volume source remains separate from the memory-backed SCI
  component and is not yet routed through POSIX.

### Repository Layout

The [component map](components/AGENTS.md) groups sources by owner. To determine which code shares authority, trace imports from the [standard](kernel/kernel-root.in) or [minimal](kernel/kernel-root-minimal.in) root, then check the [SCI build entries](scripts/build-images.sh) and [loader](components/runtime/sci-loader.in). Moving a source file does not change its execution domain.
