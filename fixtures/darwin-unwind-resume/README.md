# Darwin cleanup and `_Unwind_Resume`

Run `resume.macho` without arguments on both macOS and Space. Success means **exit 0** and the exact stdout in `expected.txt` (`sSiChbKe` followed by LF). On a Mac:

```sh
cd fixtures/darwin-unwind-resume
arch -x86_64 ./resume.macho >native.txt && diff -u expected.txt native.txt
```

`frames.cc` uses an ordinary C++ destructor inside an outer `catch (...)`. Clang emits both landing pads, the call-site tables, and the call to `_Unwind_Resume`. There is no direct path from the destructor to the catch. `probe.c` raises one statically allocated foreign exception through the imported system unwinder. The fixture supplies only the personality and catch entry/exit hooks for its own two frames: it does not implement stack walking, context restoration, exception allocation, or general C++ exception handling.

| Event | Where it must occur |
| --- | --- |
| `s`, `S` | Search visits the inner cleanup, then selects the outer catch. |
| `i`, `C` | Phase 2 installs the inner pad. The destructor body runs once, then Clang's pad calls Resume with the exception argument. |
| `h`, `b` | After Resume, phase 2 installs the outer handler with the handler-frame flag. Catch entry checks the delivered exception pointer. |
| `K`, `e` | The catch body runs; catch exit completes. |

The client checks each event before accepting the next. If the provider skips the inner pad, installing the handler produces `sSh`. If the pad omits its destructor, the trace is `sSih`; if it executes that destructor twice, `sSiCC`. Each fails at the first unexpected event, prints the partial trace, and exits 1. `main` prints the successful trace only after the outer frame returns.

## Rebuild and inspect

From the repository root, using Debian Clang/LLD 19.1.7 and the [pinned 10.12 SDK](../darwin-cli/README.md#rebuild-and-check):

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-unwind-resume/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/resume-rebuilt"
exe=$work/resume-rebuilt/resume.macho
llvm-objdump-19 --macho -d --unwind-info --bind --lazy-bind "$exe"
```

The rebuild checks the sole dylib, exact imports, and the sequence of calls in `_inner`, then compares the rebuilt binary byte-for-byte. `__unwind_info` contains two LSDA descriptors and one fixture-owned personality. The inner pad saves `%rax` (exception object), records `'C'`, then passes the saved object in `%rdi` to the Resume stub.

**Imports** (Mach-O spellings; all from `/usr/lib/libSystem.B.dylib`): `__Unwind_RaiseException`, `__Unwind_Resume`, `__Unwind_GetIP`, `__Unwind_SetIP`, `__Unwind_SetGR`, `__Unwind_GetRegionStart`, `__Unwind_GetLanguageSpecificData`, `_puts`, `_exit` (C `exit`), and `dyld_stub_binder`. No Objective-C runtime, libc++abi, or private dyld API is linked.
