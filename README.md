# Space

Space is a component-based operating system written in Inauguration. Switch between Orbit and Alpenglowed in **Settings → Desktop Shell**.

| Orbit | Alpenglowed |
| --- | --- |
| [![Orbit with Terminal, Files, and Calculator](docs/screenshots/orbit.png)](docs/screenshots/orbit.png) | [![Alpenglowed with Terminal, Files, and System Monitor](docs/screenshots/alpenglowed.png)](docs/screenshots/alpenglowed.png) |

These are x86_64 QEMU captures from the [optional guest renderer build](https://github.com/softwarecorporation/space/pull/111). Select either image for the full 1920 × 1080 frame.

## Architecture

Space has five layers:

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
        S2["Station 2: SpaciousFS Engine\n(fs2-layout/block/inode/dir/file.in)"]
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
**Settings → Desktop Shell** between **Orbit**
(Activities Overview search across apps/files/math, window preview focus/close, 4 workspaces,
13-app Dash, five-column Show Apps grid, calendar & quick-settings popovers) and an **Alpenglowed**
tiling shell (numbered workspace strip, scrolling command bar with SpaciousFS `/query` search, inline math,
and `> cmd` inline shell), together with **13 native windowed apps** (Terminal, Files, Text
Editor, Calculator, System Monitor, Settings, Clocks, Hex Inspector, Tasks, Component Graph,
Reader, Base Converter and Calendar).
`fb mode <w> <h>` and `fb scale <2|3>` switch validated BGA resolutions (`1024×768`,
`1280×720`, `1920×1080`) and rational scales (`100%` / `150%`). The compositor and SCI v2
shell render Geist Regular, Geist Bold, and fixed-cell Geist Mono from a
[bundled TrueType subset](docs/plans/2026-10-19-display-text-architecture.md#desktop-truetype-profile)
(`assets/fonts/SpaceGeist.ttf`, 634 glyphs); unmapped characters get a fallback box.
Maintained checks cover shell + full runtime display/input (preempt-stop), SCI v2 desktop
shells (`scripts/check-desktop-shells.py`), SCI loader (`hello`/`uecho`/`inflate`), execve SCI from FS,
Linux demo / ELF personality, VFS, SpaciousFS operations (`scripts/check-spaciousfs-ops.sh`), NVMe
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
preinstalled dynamic apps** loaded on demand via `runapp <app> [args]` (or `desktop orbit` /
`desktop alpenglowed`) (`scripts/check-image-variants.sh`).
Those `runapp` domains still run at CPL0 on the kernel identity map, so apps are not
hardware-isolated; their declared grants are checked at load and by `int 0x80`
syscalls, not by the kernel exports apps call directly. Timer
preemption runs only during boot; `kernel-entry` stops it before the shell.

At the standard prompt, `inflate` loads a serial-only user SCI (kind 75).
Its shared library `libinflate` (kind 74) runs `miniz_oxide` and `adler2` in
the caller's domain. The guest prints the decoded text and Adler-32 checksum,
then flips a trailer bit and verifies that the library rejects the stream.

`base64` runs a serial-only diagnostic (kind 77) against `libbase64` (kind 76).
Each input is at most one Base64 quantum (four characters). The low 32 bits
of each printed word contain the decoded length followed by three bytes,
zero-padded on the right. `ffffffff` means rejection. The image-variants
gate compares `base64-guest.log` with `base64-host.log` from a native Cargo
build, including empty input, binary data, bad padding and nonzero pad bits.

`unpack` (kind 78) is one guest that calls both Rust providers. It decodes
Base64 text with `libbase64`, inflates the decoded zlib stream with
`libinflate` and prints the Adler-32 and text of the result. The request
holds a zero-padded 17-byte payload and a selector at offset 17. The guest
and host oracle report `bad stream` if the decoded payload exceeds 17 bytes.
The image-variants gate compares every `unpack:` line with `unpack-host.log`
from a native Cargo oracle that runs the same two provider crates. The 11
inputs cover three valid streams (including an 11-byte stream), three Base64
rejections, four inflate rejections and one oversized 18-byte payload.
A copy of the image with one Base64 character changed must change exactly
one result, and removing either provider must deny the guest before a
domain is mapped.

`rustcalc` (kind 80) is the application lab's Rust mode. Its shared
library `libcalc` (kind 79) is an integer calculator written in Rust that
the Inauguration compiler builds as a native SCI library. For the three
inputs of the lab's calculator scenario, the guest prints the same lines
as the native `calc` app. `scripts/check-rust-calc.py` runs the calculator
and the guest in one QEMU boot, requires the guest's lines to equal the
calculator's lines and those of a host Cargo build of the same crate, and
checks that the guest is refused without its library. On the minimal image,
which has neither the guest nor the library, nothing may be loaded.
The application lab runs it as its `native-rust` gate.

`chain` (kind 82) is a guest for a crate chain. The wrapper crate in
`libchain` (kind 81) calls the Base64 decoder crate that `libbase64` links,
and the Inauguration compiler links both into that one library. The guest
asks it for the integer that each Base64 text encodes and prints one line
per text. `scripts/check-rust-chain.py` requires the guest's lines to equal
those of a host Cargo build of the same wrapper crate, requires the guest
to be refused without `libchain`, and checks that the guest also runs in an
image without the Base64 shared library, because the chain is linked into
one library. The application lab runs it as its `native-rust-chain` gate.

`generic` (kind 84) calls `libgeneric` (kind 83), which Inauguration compiles
directly from Rust to SCI. A generic function returns a `u8` and an `i64`
in two field initializers. The first two digits show the order of the calls
(24 or 42). The last two show the values in field order (37 either way).
The lab's `native-rust-generic` parity gate runs `scripts/check-rust-generic.py`
to compare both QEMU lines with a host Cargo build of the same crate.
It also checks refusal before domain mapping without `libgeneric` and
unavailability on minimal. `scripts/check-image-variants.sh` requires exactly
three library exports: `generic_trace` and the `u8` and `i64` specializations.
No gate executes a function that returns a generic record. The compiler treats
a named record return as fallible, but the SCI runtime provides no writable
error slot for the caller. CI checks that refusal separately with
`scripts/check-rust-record-boundary.py`.

Both boot prompts accept up to 254 printable ASCII bytes per command. On
overflow they discard the whole line through Enter without executing it or
adding it to history. Pipes and redirection share one 16 KiB capture buffer
per prompt session. A pipe to a file reports success only after the write succeeds.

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

For `standard.bin`, use the compiler revision pinned in `.github/workflows/ci.yml`
with Rust SCI linking, GNU x86-64 binutils and `rustup target add x86_64-unknown-none`.
`bash scripts/build-images.sh --variant minimal` skips the Rust provider.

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
bash scripts/check-image-formats.sh            # SCI packer + SpaciousFS/SCI headers
bash scripts/check-runtime-honesty.sh          # TCP/PCI/SpaciousFS/ELF honesty contracts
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
python3 scripts/check-desktop-shells.py --image /tmp/space-images/standard.bin               # SCI v2 Orbit & Alpenglowed desktop shells gate
python3 scripts/check-display-output-text.py --in "$HOME/.cargo/bin/in"                     # QEMU BGA modes (1080p/720p/768p), scales & Geist TrueType gate
bash scripts/check-spaciousfs-ops.sh     # SpaciousFS tombstones, inline-to-block & superblock checks
bash scripts/check-image-variants.sh  # standard + minimal images & all 15 SCI v2 apps
bash scripts/check-spdp-composite.sh  # SPDP surface-pipeline proof
bash scripts/check-spdp-protocol.sh    # SPDP wire-format / parser contract
bash scripts/check-audit-fixes.sh     # kernel-audit hardening assertions
bash scripts/check-linux-elf.sh       # Linux ELF personality
bash scripts/check-volume-deep-soak.sh # Volume RPC: fill NVMe backing, retry, reclaim and verify across two remounts
python3 scripts/check-volume-interrupt.py # Interrupt promotion and deletion; verify restart and block reuse
bash scripts/check-fs-dirs.sh         # mkdir/rmdir/mv/rm full coverage
bash scripts/check-personalities.sh   # Linux/Windows/Darwin personalities
bash scripts/check-darwin-macho.sh    # trusted in-place Mach-O fixture
```

Browser demo: run the [x86_64 desktop](docs/v86-website.md) in v86_64 and switch between Orbit and Alpenglowed in Settings.

## Repository layout

Start with the [repository map](AGENTS.md) for ownership and the [component map](components/AGENTS.md) for entry points and checks. Directory names group source files; the kernel imports and SCI manifests determine what runs together.

```
kernel/
  kernel-root.in            central nanokernel hub component
  kernel-root-minimal.in    reduced boot graph with the same dynamic linker
  guest-service.in          SCI guest component example
components/
  *-hub.in                  standard kernel subsystem imports and initialization
  ui-tokens.in              shared visual constants
  core/                     CPU, memory, capabilities, channels and scheduling
  runtime/                  supervision, SCI loading, processes and preemption
  devices/                  PCI, USB, PS/2, serial, speaker and time
  storage/                  NVMe, volumes, SpaciousFS and VFS
  network/                  NIC, stack, DHCP and DNS
  shell/                    serial commands, diagnostics and self-tests
  apps/                     standalone runapp programs
  guests/                   libspace, APP-API and dynamic linking probes
  desktop/                  SCI desktop, window manager, shells and windowed apps
  display/                  compositor, SPDP, scaling, seat routing and fonts
  text/                     UTF-8 and word counts shared across targets
  personalities/            shared execution, Linux, Windows and ARMv6 support
  darwin/                   Mach-O loading, Mach and Darwin translation
boot/
  multiboot.asm             x86_64 CPU bring-up (32-bit → long mode)
scripts/
  check-parallel.py         45-suite multi-threaded parallel verification runner
  check-ttf-font.py         TrueType & OpenType font platform verification gate
  pack-ttf-asset.py         SFNT inspector, verifier & asset generator
  check-desktop-shells.py   SCI v2 Orbit & Alpenglowed desktop shells QEMU gate
  check-spaciousfs-ops.sh      SpaciousFS directory tombstones & inline promotion gate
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
