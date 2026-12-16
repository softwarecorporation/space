# Space

Space is a component-based operating system built on a five-layer architecture:

```
       .in          ← native language
       ↑
 Inauguration       ← compiler — the real OS contract
       ↑
      SCI           ← component image format (replaces ELF)
       ↑
    Space           ← operating system, component runtime
       ↑
 Nanokernel         ← hardware enforcement layer
```

```mermaid
flowchart TD
    subgraph Lang["Source Authority (.in)"]
        IN[".in Component & Interface Declarations\n(capabilities, object schemas, deterministic code)"]
    end

    subgraph Compiler["Inauguration Compiler (Generic Contract)"]
        IR["Frontend → Core IR → MIR\n(Capability, Effect & Type Proofs)"]
        Emit["Freestanding Native Emitter\n(x86_64-unknown-none / thumbv8m.main-none-eabi)"]
        IR --> Emit
    end

    subgraph Targets["OS & Embedded Component Contracts"]
        subgraph SpaceOS["Space (x86_64 Desktop & Server OS)"]
            SCI["SCI v2 Artifact & Metadata Sidecar\n(Imports/Exports, Grants, Schemas)"]
            Loader["Space Runtime / Dynamic Linker\n(Grant Subset Check, Symbol Patching)"]
            Nano["Space Nanokernel\n(CPL0/CPL3 Domains, Page Tables, Channels)"]
            Desktop["Hypermodular Desktop & Services\n(display-output, display-text, layout, commandbar, SPDP)"]
            SCI --> Loader --> Nano --> Desktop
        end

        subgraph SubspaceOS["Subspace (ARMv8-M Embedded OS)"]
            SCIE["SCI-E Artifact & UF2 Image"]
            MPU["Static RAM Topology, Typed Ports & PMSAv8 MPU"]
            SCIE --> MPU
        end
    end

    IN --> IR
    Emit -->|"--emit boot / static-lib"| SCI
    Emit -->|"thumbv8m.main-none-eabi"| SCIE
```

The native model is **component + capability + object + execution graph** — not
process + file + syscall + user. Linux, Darwin, and Windows personalities are
kernel-linked `.in` translators in the same boot image (`components/personalities/linux.in`,
`darwin.in`, `windows.in`, `posix.in`). They are not isolated processes.

Kernel-linked service domains clone the 4 GiB identity map and run at CPL0;
that is not isolation. SCI user guests have a separate CPL3 path. See
[`architecture.md`](architecture.md) for the exact boundaries.

**Design priority:** hypermodular components and explicit capability/interface
contracts, with a minimal nanokernel and generic Inauguration → SCI tooling. The
current root links services as boot scaffolding. The [original desktop design](docs/plans/2026-10-19-command-desktop.md)
uses simple tiling and a command bar with separate layout, input, compositor and
application responsibilities. [AGENTS.md](AGENTS.md) records the contributor invariants.
Resolution, scaling and multiple typefaces are specified and tracked in the
[display and text architecture](docs/plans/2026-10-19-display-text-architecture.md).
See the [cross-repository architecture](docs/plans/2026-10-19-three-repository-architecture.md) for Subspace and Inauguration.

### Radial Mind-Map & Metro-Map Architecture

Space's kernel and services are organized around a **Central Nanokernel Hub (`kernel/kernel-root.in`)** radiating outward into six modular **Metro Lines** (`*-hub.in`), where each station owns a single focused responsibility:

```mermaid
flowchart TD
    Center(("(( CENTRAL HUB ))\nNanokernel Core\nkernel-root.in"))

    subgraph CoreRing["Inner Ring: Hardware & Capability Enforcement"]
        CPU["CPU & MSR Intrinsics\n(cpu.in: cr3, ltr, rdmsr, wrmsr64)"]
        Dom["Domains & Page Tables\n(domain.in: CPL0 / CPL3 U=1)"]
        Cap["Objects & Capabilities\n(object.in / syscall.in)"]
        IPC["Channel & Ring Fabric\n(channel.in / pci.in)"]
    end

    Center --- CPU
    Center --- Dom
    Center --- Cap
    Center --- IPC

    subgraph LineDesktop["Metro Line 1: Desktop & Display (desktop-hub.in)"]
        D1["Station 1: Output & Scale\n(display-output.in)"]
        D2["Station 2: 16x16 AA Typography\n(display-text.in + font.in)"]
        D3["Station 3: Tiling Layout\n(display-layout.in)"]
        D4["Station 4: Command Launcher\n(display-commandbar.in)"]
        D5["Station 5: System Inspector\n(display-utilities.in)"]
        D6["Station 6: Terminal TTY0/TTY1\n(display-terminal.in)"]
        D7["Station 7: Seat & Cursor\n(display-seat.in + mouse.in)"]
        D8["Station 8: SPDP 32B Server\n(display-spdp.in)"]
        D1 --> D2 --> D3 --> D4 --> D5 --> D6 --> D7 --> D8
    end

    subgraph LineRuntime["Metro Line 2: Runtime & SCI (runtime-hub.in)"]
        R1["Station 1: Boot Image Table\n(boot-image.in)"]
        R2["Station 2: SCI v2 Dynamic Linker\n(sci-loader.in)"]
        R3["Station 3: Supervisor & Preempt\n(supervisor.in + preempt.in)"]
        R4["Station 4: Process & Thread Table\n(process.in + sched.in)"]
        R1 --> R2 --> R3 --> R4
    end

    subgraph LineStorage["Metro Line 3: Storage & VFS (storage-hub.in)"]
        S1["Station 1: NVMe PCIe Driver\n(nvme.in)"]
        S2["Station 2: SparkFS Engine\n(fs2-layout/block/inode/dir/file.in)"]
        S3["Station 3: VFS & Wallclock\n(vfs.in + services/time.in)"]
        S1 --> S2 --> S3
    end

    subgraph LineNet["Metro Line 4: Network Stack (net-hub.in)"]
        N1["Station 1: Intel e1000 NIC\n(net.in)"]
        N2["Station 2: TCP/UDP Socket Table\n(netstack.in)"]
        N3["Station 3: DHCP & DNS Resolver\n(dhcp.in + dns.in)"]
        N1 --> N2 --> N3
    end

    subgraph LinePers["Metro Line 5: Edge Personalities (personality-hub.in)"]
        P1["Station 1: Foreign CPL3 Runner\n(foreign-exec.in)"]
        P2["Station 2: Linux POSIX / ELF64\n(linux.in + posix.in)"]
        P3["Station 3: Darwin Mach-O\n(darwin.in + darwin-macho.in)"]
        P4["Station 4: Windows Win32 / PE32+\n(windows.in + windows-pe.in)"]
        P1 --> P2 --> P3 --> P4
    end

    subgraph LineDiag["Metro Line 6: Diagnostics & Shell (diagnostics-hub.in)"]
        G1["Station 1: Interactive Shell & Editor\n(shell.in + editor.in)"]
        G2["Station 2: System Fetch & Determinism\n(diagnostics.in + determinism.in)"]
        G3["Station 3: Self-Test & Contract Suites\n(selftest.in + libc-test.in + vfs-test.in)"]
        G1 --> G2 --> G3
    end

    Dom ==> D1
    Cap ==> R1
    IPC ==> S1
    IPC ==> N1
    Dom ==> P1
    Cap ==> G1
```

### Hypermodular Desktop & Display Pipeline

```mermaid
flowchart LR
    subgraph Input["Seat & Input Station"]
        PS2["PS/2 & USB HID + Cursor\n(display-seat.in / mouse.in / usb.in)"]
    end

    subgraph Shell["Command & Layout Stations"]
        Bar["Command Bar\n(display-commandbar.in)\nQuery, Filter & Dispatch"]
        Layout["Tiling & Window Layout\n(display-layout.in)\nColumns, Gaps & Min-Size"]
    end

    subgraph Text["Typography & Asset Station"]
        Fonts["16x16 AA Dual Typefaces (font.in)\n• Space UI Sans (Proportional AA16)\n• Space Term Mono (Fixed AA16)"]
        TTF["Scalable TTF/OTF Vector Engine (font-ttf.in)\n• SFNT Container (TTF + OTF/CFF)\n• cmap Format 4/0 BMP Resolver\n• Quadratic Bezier Subdivider\n• 4x Supersampled AA Rasterizer"]
        TextEng["Text Engine (display-text.in)\n• Multi-Face Selector (Mono/Sans/TTF)\n• SFNT/SFNT1 Asset Validator\n• Dynamic Scalable Glyph Cache\n• UTF-8 Decode & Fallback Box"]
        Fonts --> TextEng
        TTF --> TextEng
    end

    subgraph Panels["Window Surface Stations"]
        Term["Terminal Sessions\n(display-terminal.in)"]
        Util["System Inspector\n(display-utilities.in)"]
        SPDP["SPDP 32B Server\n(display-spdp.in)"]
    end

    subgraph Output["Compositor & Output Station"]
        Out["Output & Scale Contract\n(display-output.in)\n1024x768 / 1280x720 / 1920x1080\nRational Scale (2x 100%, 3x 150%)"]
        Comp["Compositor & Damage Blitter\n(display.in)"]
        Out --> Comp
    end

    PS2 --> Comp
    Comp --> Bar
    Bar --> Layout
    Layout --> Comp
    TextEng --> Comp
    Term --> Comp
    Util --> Comp
    SPDP --> Comp
```

## Status

The nanokernel root, written in `.in` and compiled by
[Inauguration](https://github.com/softwarecorporation/inauguration), enters x86_64 long mode
under QEMU. Space ships both the kernel-linked Classic compositor (`desktop` via
`components/display/display.in`, `display-output.in`, `display-text.in`, `display-layout.in`,
`display-commandbar.in`, `font.in`, and PS/2 `components/devices/mouse.in`) and an **SCI v2
graphical desktop shell** (`components/desktop/app-desktop.in`, boot kind `49`, documented in
[`docs/desktop-shells.md`](docs/desktop-shells.md)) offering live switching only in
**Settings → Desktop Shell** between a **GNOME 47-style smoked glass** shell
(Activities Overview search across apps/files/math, window preview focus/close, 4 workspaces,
11-app Dash, five-column Show Apps grid, calendar & quick-settings popovers) and an **Alpenglowed**
command-bar/tiling shell (scrolling command bar with SparkFS `/query` search, inline math,
and `> cmd` inline shell), together with **11 native windowed apps** (Terminal, Files, Text
Editor, Calculator, System Monitor, Settings, Clocks, Hex Inspector, Tasks, Component Graph, Reader).
`fb mode <w> <h>` and `fb scale <2|3>` switch validated BGA resolutions (`1024×768`,
`1280×720`, `1920×1080`) and rational scales (`100%` / `150%`). The compositor and SCI v2
shell render Geist Regular, Geist Bold, and fixed-cell Geist Mono from a
[bundled TrueType subset](docs/plans/2026-10-19-display-text-architecture.md#desktop-truetype-profile)
(`assets/fonts/SpaceGeist.ttf`, 634 glyphs); unmapped characters get a fallback box.
Maintained checks cover shell + full runtime display/input (preempt-stop), SCI v2 desktop
shells (`scripts/check-desktop-shells.py`), SCI loader (`hello`/`uecho`), execve SCI from FS,
Linux demo / ELF personality, VFS, SparkFS operations (`scripts/check-sparkfs-ops.sh`), NVMe
volume multi-file + deep soak, UDP/TCP data path, DHCP lease, DNS A for dotted names, and
personalities (Linux/Windows/Darwin). Components are dynamically linked: SCI v2 images carry
export/import tables and the loader binds user components against `libspace` and `appapi` at
load time. The nanokernel is itself a link provider (its boot image carries an export table;
1,100+ symbols registered at boot), loaded modules register their own exports for later
modules, and a dynamic module importing an unknown symbol is denied while boot continues
(`scripts/check-dynamic-modules.sh`).

**Space 0.1.0** ships two images (`scripts/build-images.sh`): a full
**standard** image (network, NVMe/USB, personalities, display, SCI v2 desktop) and a **minimal**
image (core dynamic nanokernel + filesystem shell, ~3x smaller). Both carry
14 preinstalled CLI/filesystem SCI v2 dynamic apps (`calc`, `notes`, `hd`, `sysmon`, `bench`,
`files`, `clock`, `sum`, `man`, `sysinfo`, `grep`, `wc`, `tree`, `diff`), and `standard.bin`
also packs `desktop` (`app-desktop.sci`, kind `49`), bringing the standard image to **15
preinstalled dynamic apps** loaded on demand via `runapp <app> [args]` (or `desktop gnome` /
`desktop alpenglowed`) (`scripts/check-image-variants.sh`).
Those `runapp` domains still run at CPL0 on the kernel identity map, so apps are not
hardware-isolated; their declared grants are checked at load and by `int 0x80`
syscalls, not by the kernel exports apps call directly. Timer
preemption runs only during boot; `kernel-entry` stops it before the shell.

Subsystem status is tracked in [`architecture.md`](architecture.md).
The [capability architecture roadmap](docs/plans/2026-11-05-capability-architecture-roadmap.md)
distinguishes current enforcement from proposed capability, service-graph and
recovery slices.
Linux/Windows/Darwin personality progress: [`docs/personalities-roadmap.md`](docs/personalities-roadmap.md).

## Benchmarks

Measured on macOS ARM64 (M3 TCG), Inauguration v0.9.3 via `scripts/bench-boot.sh`
(5 iterations, median / min / max).

| Metric | Median | Min | Max |
|--------|--------|-----|-----|
| Boot image size | 542,332 B | — | — |
| Kernel compile (warm) | 132 ms | 103 ms | 187 ms |
| Boot to interactive shell | 676 ms | 611 ms | 769 ms |
| Boot to halt | 1,095 ms | 955 ms | 1,326 ms |

Measured via serial output polling on Apple M3 (macOS, QEMU TCG).

### Performance notes

- Boot-to-shell is ~700 ms class on M3 TCG; dominated by firmware + serial path.
- The warm compile path is cached by source hash; repeated edits rebuild fast.
- `scripts/boot.sh` drops into an interactive shell. Type `halt` to exit.
- `scripts/bench-boot.sh` runs 5 iterations and reports median/min/max.
- Shell `desktop` starts the kernel-linked display + PS/2 mouse path.

## Target architectures

| Arch | Compiler status | Kernel status |
|------|-----------------|---------------|
| x86_64 | Native lowering, boot image, ELF object | Boots verified subsystems |
| ARM64 | Native lowering, boot image, ELF object | Platform boot work remains |
| RISC-V | Planned | — |

## Build and run

Requirements: `clang`, `nasm`, `qemu-system-x86_64`, and Inauguration —
installed from crates.io (`cargo install inauguration --locked`), a sibling
checkout at `../inauguration`, or via `$INAUGURATION_DIR`. There is no vendor
submodule. On a fresh orb, `.agents/setup` fetches the kernel CI revision from
[softwarecorporation/inauguration](https://github.com/softwarecorporation/inauguration)
into `../inauguration`. Existing compiler checkouts are left in place. The
first kernel build compiles `in` from that source if needed.

```sh
cargo install inauguration --locked
```

```sh
bash scripts/check-all.sh             # static gates + QEMU boot + audit hardening
bash scripts/check-qemu-boot.sh       # full boot verification
bash scripts/build-multicomponent.sh  # SCI component loading demo
bash scripts/check-sci-contract.sh    # metadata validation
bash scripts/check-architecture-boundaries.sh  # component authority gate
bash scripts/check-kernel-contracts.sh         # syscall/domain/net host contracts
bash scripts/check-image-formats.sh            # SCI packer + SparkFS/SCI headers
bash scripts/check-runtime-honesty.sh          # TCP/PCI/SparkFS/ELF honesty contracts
bash scripts/check-process-vfs.sh              # process table / VFS / DHCP / libc
bash scripts/check-personality-abi.sh          # Linux/Darwin/Windows syscall ABI
bash scripts/check-qemu-smoke.sh               # boot to serial shell + hardening
bash scripts/check-qemu-shell.sh               # help / ps / mem over serial
bash scripts/check-network.sh         # e1000 ARP/UDP test
bash scripts/check-terminal-editor.sh # serial editor save test
bash scripts/check-desktop-visual.sh  # desktop / display visual path
bash scripts/check-desktop-damage.sh  # moving-window compositor bench
python3 scripts/check-commandbar.py --in "$HOME/.cargo/bin/in" --out /tmp/space-commandbar  # command bar & layout model/JIT/native gate
python3 scripts/check-desktop-launcher.py --in "$HOME/.cargo/bin/in"                        # QEMU PS/2 command bar, tiling & pointer gate
python3 scripts/check-desktop-shells.py --image /tmp/space-images/standard.bin               # SCI v2 GNOME & Alpenglowed desktop shells gate
python3 scripts/check-display-output-text.py --in "$HOME/.cargo/bin/in"                     # QEMU BGA modes (1080p/720p/768p), scales & Geist TrueType gate
bash scripts/check-sparkfs-ops.sh     # SparkFS tombstones, inline-to-block & superblock checks
bash scripts/check-image-variants.sh  # standard + minimal images & all 15 SCI v2 apps
bash scripts/check-spdp-composite.sh  # SPDP surface-pipeline proof
bash scripts/check-spdp-protocol.sh    # SPDP wire-format / parser contract
bash scripts/check-audit-fixes.sh     # kernel-audit hardening assertions
bash scripts/check-linux-elf.sh       # Linux ELF personality
bash scripts/check-volume-deep-soak.sh # NVMe volume deep soak
bash scripts/check-fs-dirs.sh         # mkdir/rmdir/mv/rm full coverage
bash scripts/check-personalities.sh   # Linux/Windows/Darwin personalities
bash scripts/check-darwin-macho.sh    # trusted in-place Mach-O fixture
```

Browser demo (Alpenglow-style v86 shell, built with moonshine): see [`docs/v86-website.md`](docs/v86-website.md) and `website/`.

## Repository layout

```
kernel/
  kernel-root.in            central nanokernel hub component
  guest-service.in          SCI guest component example
  v86-kernel.in             browser/v86 kernel variant
components/
  cpu.in                    x86_64 CPU control & MSR wrappers (cr3, ltr, rdmsr, wrmsr64)
  desktop-hub.in            Desktop & Display Metro Line hub
  runtime-hub.in            Runtime & SCI Metro Line hub
  storage-hub.in            Storage & VFS Metro Line hub
  net-hub.in                Network Stack Metro Line hub
  personality-hub.in        Edge Personalities Metro Line hub
  display.in                kernel-linked compositor & damage engine (shell `desktop`)
  display-output.in         output modes, rational scale & coordinate transforms
  display-text.in           dual-typeface roles, SFNT1 validator, UTF-8 & fallback box
  display-layout.in         titlebar-aware horizontal tiling policy
  display-commandbar.in     command bar query, filtering & action dispatch
  display-utilities.in      System Inspector panel (sidebar, display, typeface & seat cards)
  display-terminal.in       TTY0/TTY1 terminal session buffers & status header strip
  display-seat.in           cursor bitmap & pointer/keyboard seat routing
  display-spdp.in           SPDP 32-byte protocol server & shared memory pools
  font.in                   16x16 AA bitmap fallback glyph atlases
  font-ttf.in               freestanding TTF/OTF SFNT parser, Bezier subdivider & AA rasterizer
  font-asset-spacesans.in   embedded SpaceGeist TrueType bundle table (Regular, Bold, Mono)
  app-desktop.in            SCI v2 desktop shell entry (kind 49, GNOME + Alpenglowed)
  desktop-chrome.in         framebuffer primitives, icons, RTC clock & expression engine
  desktop-wm.in             window state, 4 workspaces & 2-column tiling policy
  desktop-apps.in           7 core windowed desktop apps (Terminal through Clocks)
  desktop-apps-extra.in     extended windowed apps (Hex Inspector, Tasks, Component Graph)
  desktop-reader.in         read-only SparkFS document viewer
  desktop-gnome.in          GNOME 47-style smoked glass chrome, Overview, Dash & popovers
  desktop-alpenglowed.in    Alpenglowed status pills, scrolling command bar & tiled stage
  text-count.in             shared line/word/byte counter for app-wc and desktop Text Editor
  display-standalone.in     standalone display SCI component
  libspace.in               shared-library SCI (kind 7, C-library-style utilities)
  appapi.in                 shared-library SCI (kind 14, APP-API v1 platform contract)
  app-*.in                  preinstalled dynamic apps (kinds 9-13, 15-19, 49-53)
  mouse.in                  PS/2 mouse input
  shell.in                  interactive serial shell
  pci.in                    PCI bus enumeration
  volume-mem.in             memory-backed Volume SCI component
  linux.in / windows.in / darwin.in   OS personality surfaces
boot/
  multiboot.asm             x86_64 CPU bring-up (32-bit → long mode)
scripts/
  check-parallel.py         45-suite multi-threaded parallel verification runner
  check-ttf-font.py         TrueType & OpenType font platform verification gate
  pack-ttf-asset.py         SFNT inspector, verifier & asset generator
  check-desktop-shells.py   SCI v2 GNOME & Alpenglowed desktop shells QEMU gate
  check-sparkfs-ops.sh      SparkFS directory tombstones & inline promotion gate
  check-qemu-boot.sh        full boot verification
  check-desktop-visual.sh   desktop / display visual path
  check-desktop-launcher.py QEMU PS/2 command bar, tiling & pointer checks
  check-display-output-text.py  output modes, scales, dual typefaces & UTF-8 checks
  check-linux-elf.sh        Linux ELF personality
  check-volume-deep-soak.sh NVMe volume deep soak
  check-fs-dirs.sh          mkdir/rmdir/mv/rm full coverage
  check-personalities.sh    Linux/Windows/Darwin personalities
  bench-boot.sh             boot timing (median/min/max)
```

## Relationship to Inauguration

Per [`AGENTS.md`](AGENTS.md), Space owns the OS contracts, examples, SCI profile,
and boot plan. Inauguration owns the generic compiler capabilities:

- freestanding target support (`x86_64-unknown-none`)
- SCI-compatible component metadata emission
- native x86_64 lowering, instruction encoding, boot image assembly
- Core IR optimization
- multi-frontend support (.in, Rust, Go, V, Tree-sitter polyglot)

Inauguration does not depend on this repository. Space does not add
Space-branded targets to Inauguration.

## License

[Mozilla Public License 2.0](LICENSE)
