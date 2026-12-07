#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"
cc=(clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -fno-omit-frame-pointer -Wall -Wextra -Werror)
"${cc[@]}" -c "$here/frames.cc" -o "$out/frames.o"
"${cc[@]}" -c "$here/probe.c" -o "$out/probe.o"
exe=$out/resume.macho
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/frames.o" "$out/probe.o" -lSystem -o "$exe"

llvm-objdump-19 --macho --dylibs-used "$exe" | awk 'NR > 1 {print $1}' | \
    cmp - <(printf '%s\n' /usr/lib/libSystem.B.dylib)
llvm-nm-19 --undefined-only --just-symbol-name "$exe" | cmp - <(printf '%s\n' \
    __Unwind_GetIP __Unwind_GetLanguageSpecificData __Unwind_GetRegionStart \
    __Unwind_RaiseException __Unwind_Resume __Unwind_SetGR __Unwind_SetIP _exit _puts dyld_stub_binder)

# Scope the check to the cleanup frame: merely importing Resume proves nothing.
llvm-objdump-19 --macho -d "$exe" | awk '
    /^_inner:$/ {inner = 1; next} /^[[:alnum:]_]+:$/ {inner = 0}
    inner && /callq.*_raise_probe$/ {raised = 1}
    inner && raised && /callq.*_record$/ {cleanup = 1}
    inner && cleanup && /callq.*symbol stub for: __Unwind_Resume$/ {resume = 1}
    END {exit !resume}'
cmp "$here/resume.macho" "$exe"
