# OS Personalities Roadmap

Branch: `main` (personalities merged; translator depth 1–30 Windows + Darwin BSD surface).

Space does **not** put POSIX / Win32 / XNU in the nanokernel. Personalities are
`.in` **translator microservices**: foreign-shaped call numbers map onto Space
VFS, process, serial, net, and caps. Same idea as ReactOS (`ntdll` → `ntoskrnl`)
and Darwin (BSD layer over Mach) — see [`personalities.md`](personalities.md).

Current fixture coverage includes validated ELF, Mach-O, and PE execution,
bounded Linux/Darwin hardware syscalls, and selected Windows imports for serial
output, read-only file I/O, and exit back to the shell. See the current
[trusted fixture limits and checks](personalities.md#trusted-mach-o-fixture-path).
The Linux serial ELF and Windows console PE use a CPL3 user domain with a
private stack. With explicit `stdin` permission and a serial grant, both
fixtures transform input across two launches. This is serial input only,
without a focused desktop surface. The Windows file fixture calls trusted
adapters at CPL0.

The separate [Windows terminal profile](personalities.md#windows-terminal-boot-profile)
runs an upstream Win64 number-counting program in a focused Space terminal.
It loads three sections and binds four console imports. Process startup data,
the CRT and Windows GUI APIs remain outside that profile.

The separate [Linux console profile](personalities.md#linux-console-boot-profile)
runs upstream `cat`, `wc`, `hexdump` and `rev` with multiple load segments,
stdin, EOF and fresh launches. The [terminal profile](personalities.md#linux-terminal-boot-profile)
runs `rev` in a focused Space window. Launching from the standard desktop,
concurrent guest sessions and dynamic linking remain separate work.

Separately, `darwinmach` runs a static x86_64 Mach-O at CPL3, with a bounded
channel echo and BSD filesystem attributes. See the [tested fixture boundary](personalities.md#darwin-user-mode-message-and-filesystem-fixture)
and the [iOS/macOS contract map and app-level acceptance tests](hakios-personality-contracts.md).

## Historical translator snapshot (2026-07-15)

| Personality | Files | Approx LOC | Call surface | QEMU check |
|-------------|-------|------------|--------------|------------|
| Linux / POSIX | `linux.in` + `posix.in` | ~760 | Linux x86_64-ish syscalls (file, process, mmap, sockets, signals) | `linux` shell demo; execve SCI; volume path |
| Windows (NT-shaped) | `windows.in` | ~886 | Space-local **1–30** Win32/NT-shaped APIs | `scripts/check-windows-personality.sh` |
| Darwin (BSD-shaped) | `darwin.in` | ~908 | FreeBSD/xnu-leaning BSD nums + 2 Mach stubs | `scripts/check-darwin-personality.sh` |

**Translator ceiling:** no CSRSS, full `syscalls.master`, or Mach IPC. The bounded
PE fixture loader does not provide a general Windows environment.

---

## Active executable coverage goal

Keep growing observable Linux, Darwin and Windows behavior together with a
usable GUI test platform. The [coverage goal](compatibility-coverage-goal.md)
defines milestones, source references and acceptance evidence. Run
`scripts/check-compatibility-coverage.py --tier all --in <checkout>/in-cli/target/release/in --out <new-evidence-directory>`
to retain source/compiler hashes, per-gate logs, artifacts and a JSON result.
Individual tiers are `contracts`, `model`, `runtime` and `gui`; these evidence
levels must not be reported as interchangeable compatibility coverage.

## Research anchors

### Windows / ReactOS
- Win32 is **not** the kernel ABI.
- Path: `kernel32` / CSRSS → **`ntdll` `Nt*`/`Zw*`** → **`ntoskrnl`**.
- Space Windows personality = thin **Native/Win32-shaped** translator onto Space
  objects (handles → VFS fds / fake process handles), **not** reimplementing
  ReactOS executive managers in full.

### Darwin / XNU
- User-space loader/framework research and executable GUI slices:
  [Rosemary macOS reference](rosemary-macos-reference.md).
- Kernel = **Mach** + **BSD**.
- Files / process / POSIX-ish APIs = **BSD syscalls**.
- Mach = ports, tasks, VM messages.
- Space: BSD surface first; Mach only stubs until a real port fabric exists.

---

## What we have done

### Linux (most complete)
- [x] Personality service via domain + shared-page RPC (`linux.in` → `posix.in`)
- [x] File: open/read/write/close/stat/fstat/lseek
- [x] Process: fork/execve/wait/exit/getpid/kill (+ SIGTERM/SIGKILL)
- [x] Memory: mmap/munmap/brk
- [x] cwd/chdir
- [x] Sockets: UDP + TCP connect/send/recv path through netstack
- [x] `exec` shell + `check-execve-sci` (SCI from spaciousfs)
- [x] Volume-ready FS path for file ops

### Windows translator (Space-local call IDs 1–30)
| Range | Coverage |
|-------|----------|
| 1–10 | WriteFile, GetCurrentProcessId, ExitProcess, CreateFileA, ReadFile, CloseHandle, GetFileSize, Sleep, GetCurrentThreadId, DeleteFileA |
| 11–14 | SetFilePointer, GetStdHandle, MoveFileA, FlushFileBuffers |
| 15–24 | Create/RemoveDirectoryA, Get/SetLastError, VirtualAlloc/Free, CreateProcessA, WaitForSingleObject, GetCommandLineA, WriteConsoleA |
| 25–30 | GetModuleFileNameA, HeapAlloc/Free, CopyFileA, GetEnvironmentVariableA, OutputDebugStringA |

Typed handle table: 16-byte records; 1/2 console; 3–15 file/process; types free/console/file/process.

### Darwin translator (BSD-shaped)
| Area | Calls (examples) |
|------|------------------|
| File IO | open/read/write/close/unlink/lseek/stat/fstat/access/dup |
| Dir / cwd | mkdir/rmdir/chdir/getcwd/rename |
| Process | getpid/getuid/geteuid/kill/exit; fork/wait4/execve **wired** (demo careful) |
| Memory | mmap/munmap |
| Net | socket/connect/sendto/recvfrom |
| IPC | pipe-lite (4KB ring, max 4) |
| Mach stubs | task_self → 1; mach_msg → -1 |

### Shared infrastructure used by personalities
- VFS + SpaciousFS / Volume RPC
- Process table + SCI load / `proc-spawn-sci`
- Netstack (UDP/TCP)
- Caps + shell demos (`linux` / `windows` / `darwin`)

### Status / errno maps (M4 slice)

**Windows** (`windows.in`)

- Win32 error table (`winerror.h` subset) + NTSTATUS table, wired to two paired
  slots: `win-last-error` and `win-last-status`.
- `win-ntstatus(rc)` maps VFS/errno-shaped return codes (`-2 -5 -6 -9 -12 -13
  -16 -17 -21 -22 -28 -38 -39`) onto NTSTATUS; `win-dos-error(status)` is an
  `RtlNtStatusToDosError` subset; `win-status-from-error(err)` is its inverse
  for the `SetLastError` path.
- Every failure exit in `win-dispatch` goes through `win-set-error` /
  `win-set-status` / `win-set-error-rc`, so the two slots can never disagree.
  VFS return codes are no longer flattened to `ERROR_FILE_NOT_FOUND`.
- 0/-1-only filesystem failures are refined by an existence probe:
  mkdir → `ERROR_ALREADY_EXISTS` vs `ERROR_PATH_NOT_FOUND`, unlink/rmdir →
  `ERROR_FILE_NOT_FOUND` vs `ERROR_DIR_NOT_EMPTY`, rename → missing source vs
  occupied destination.
- New calls: 34 `RtlGetLastNtStatus`, 35 `RtlNtStatusToDosError`,
  36 `RtlGetLastWin32Error`.

**Darwin** (`darwin.in`)

- `darwin-dispatch` now wraps `darwin-dispatch-call` and records every negative
  result in `darwin-errno-last`; successful calls leave errno untouched (BSD
  semantics).
- Read/write it through the Space-local `__error()` shims: `0x2000` get,
  `0x2001` set. `darwin-errno-name` renders the number in serial logs.
- `darwin-errno` covers every `DARWIN-E*` the surface returns (ESRCH, ENOMEM,
  ENOSYS added); unknown codes fall back to `EINVAL` instead of `ENOSYS`.

Both are asserted in QEMU by golden greps, not by inspection:
`windows: LastError/NTSTATUS consistency OK` (5/5 scenarios + 10/10 rc pairs
satisfying `GetLastError() == RtlNtStatusToDosError(RtlGetLastNtStatus())`) and
`darwin: errno consistency OK` (13/13 scenarios, including Darwin ENOSYS=78
for both dispatch results and errno, internal -38 translation, closed-fd
fcntl validation, and class-tagged BSD dispatch with unsupported-class rejection).

### Automation
- `scripts/check-windows-personality.sh` — QEMU boot, `windows`, greps CreateFile/Heap/Copy path + LastError/NTSTATUS pairs
- `scripts/check-darwin-personality.sh` — QEMU boot, `darwin`, greps file + pipe|mmap|socket|stat + errno map
- `scripts/check-personalities.sh` — shared local and CI entry point: SCI metadata, both translator demos, the fixed-address Mach-O test and the foreign ELF/Mach-O/PE suite.

---

## Milestone ladder (“done enough” vs “full”)

True **full** Win32 or XNU is multi-year (ReactOS / XNU scale). Space defines
milestones that are **finishable** without lying.

### M0 — Demo stubs (done earlier)
Shell prints hello via WriteFile / write. No real FS.

### M1 — FS translator (done)
CreateFile/open + read/write/close + delete; QEMU demo complete.

### M2 — Dir / seek / process ids (done)
Seek, rename, mkdir/chdir/getcwd, GetFileSize/fstat, pids/tids.

### M3 — Process / memory / console (done / partial)
- Windows: CreateProcessA → SCI spawn, WaitForSingleObject, VirtualAlloc/Free, console/heap/env
- Darwin: fork/execve/wait4 **dispatch**, mmap, sockets, pipe-lite
- Darwin trusted in-place Mach-O fixture validation/execution: `darwinmacho`
- Still missing: safe fork+wait demo without halt; PE/general Mach-O loaders

### M4 — Service-thread parity with Linux (partial)
- [partial] Windows typed handle table (file/console/process; 16-byte records) — done on `feat/personalities`
- Windows/Darwin optional domain + shared-page RPC like `posix-service` (next)
- Event/sync object types still missing
- [x] LastError / NTSTATUS + errno consistency end-to-end (see below)

### M5 — Binary loaders (far)
- Windows: PE/COFF load into domain + ntdll-shaped entry (not full kernel32)
- Darwin: trusted single-segment fixture plus a [CPL3 linked console path](personalities.md#running-a-linked-macos-console-executable)
  for a thin Intel `LC_MAIN` binary using classic bindings. One bundled
  framework can run static Objective-C class `+load` hooks and supply one
  ordinary category's methods. Guest libobjc supports named static protocol
  lookup; general dylib loading, protocol conformance and GUI events remain missing. A bounded
  [A32 interpreter](personalities.md#crossing-a-cpu-boundary-without-a-guest-os)
  runs a static ARMv6 exit fixture; device apps still need memory, a larger
  instruction set, and ARM-specific process startup and linking.
- ReactOS-inspired: separate “Native” vs “subsystem” layers in docs + code layout

### M6 — Subsystem fidelity (multi-year)
- Windows: CSRSS-like console/window server; real NT objects; sync primitives
- Darwin: Mach ports/MIG; launchd-shaped job model; full BSD socket options
- Conformance tests against ReactOS apitests / XNU syscall suites (subset)

---

## Gap matrix (next work)

| Gap | Why it matters | Depends on |
|-----|----------------|------------|
| Typed object/handle table | Wait/DuplicateHandle realism | **Windows file/console/process done**; event/sync still open |
| Windows PE load | “Run .exe” | SCI/domain loader + reloc |
| General Darwin Mach-O load | Beyond the trusted fixed-address fixture | Address-space policy + process entry + dyld/reloc |
| Real pipe / socketpair | Shell pipelines under Darwin | channel fabric |
| Safe fork+wait demo | Process model proof | non-halting child exit |
| Personality RPC threads | Isolation like posix | domain + preempt policy |
| NTSTATUS / errno maps | Debuggable failures | **done** — see “Status / errno maps” below |
| Conformance harness | Measure “fuller” | QEMU + golden logs |

---

## How to verify

Run from the checkout under test. `IN` selects the source-built compiler.
CI supplies the optional dependency checkouts listed in [ci.yml](../.github/workflows/ci.yml);
without them the foreign suite reports which library execution tests it skips.

```sh
IN=../inauguration/in-cli/target/release/in bash scripts/check-personalities.sh
```

Interactive:
```text
space> windows
space> darwin
space> linux
```
