#!/usr/bin/env bash
set -euo pipefail
if (($# != 1)); then
    echo "usage: LIBUNWIND_DIR=... $0 OUTPUT.bin" >&2; exit 2
fi
upstream=$(realpath "${LIBUNWIND_DIR:?set LIBUNWIND_DIR to LLVM libunwind-18.1.8.src}")
out=$(realpath -m "$1")
src=$(cd "$(dirname "$0")/../services/darwin-unwind" && pwd)
cc=${CLANG:-clang}
mkdir -p "$(dirname "$out")"
build=$(mktemp -d "$(dirname "$out")/unwind-build.XXXXXXXX")
trap 'rm -rf -- "$build"' EXIT
export LC_ALL=C TMPDIR=$build
cd "$upstream"
units=(src/{libunwind.cpp,UnwindLevel1.c,UnwindRegistersSave.S,UnwindRegistersRestore.S})
inputs=(LICENSE.TXT include/*.h include/mach-o/*.h src/*.h src/*.hpp "${units[@]}")
cp --parents -- "${inputs[@]}" "$build"
cd "$build"
pin=118da2c80b09ee6306f48d1ee7d56783ff78f90b007ff3b4f73648d398a6cc17
if [[ $(sha256sum "${inputs[@]}" | sha256sum) != "$pin  -" ]]; then
    echo 'libunwind sources differ from llvmorg-18.1.8' >&2; exit 1
fi
patch --batch --fuzz=0 -p1 < "$src/guest.patch"

# Use Linux LP64 declarations, not Linux unwinding or any host libc objects.
flags=(-target x86_64-linux-gnu -Os -ffreestanding -fno-pic -fvisibility=hidden
       -fno-stack-protector -mno-red-zone -ffunction-sections -fdata-sections
       -fno-asynchronous-unwind-tables -fno-unwind-tables -DNDEBUG
       -D_LIBUNWIND_IS_BAREMETAL -D_LIBUNWIND_IS_NATIVE_ONLY -D_LIBUNWIND_NO_HEAP
       -D_LIBUNWIND_HAS_NO_THREADS -D_LIBUNWIND_HIDE_SYMBOLS -Iinclude -Isrc)
cxxflags=(-std=c++17 -fno-exceptions -fno-rtti -nostdinc++)
"$cc" "${flags[@]}" "${cxxflags[@]}" -c src/libunwind.cpp -o cursor.o
"$cc" "${flags[@]}" "${cxxflags[@]}" -c "$src/sections.cpp" -o sections.o
"$cc" "${flags[@]}" -funwind-tables -c src/UnwindLevel1.c -o level1.o
"$cc" "${flags[@]}" -funwind-tables -Wall -Wextra -Werror -c "$src/objc-eh.c" -o objc-eh.o
for unit in src/{UnwindRegistersSave,UnwindRegistersRestore}.S "$src"/{runtime,provider}.S; do
    "$cc" "${flags[@]}" -c "$unit" -o "$(basename "$unit" .S).o"
done
ld.bfd --gc-sections --orphan-handling=error --build-id=none -T "$src/provider.ld" *.o -o image.elf
# Both routines capture their own PC before stepping into the caller's image.
readelf --debug-dump=frames image.elf >frames.txt
for routine in _Unwind_RaiseException _Unwind_Resume; do
    addr=$(nm --defined-only image.elf | awk -v sym="$routine" '$3 == sym {print $1}')
    if [[ -z $addr ]] || ! grep -Fq " pc=$addr.." frames.txt; then
        echo "missing provider FDE for $routine" >&2; exit 1
    fi
done
objcopy -O binary -j .header -j .text -j .eh_frame -j .rodata image.elf image.bin
size -A -x image.elf >&2
mv image.bin "$out"
