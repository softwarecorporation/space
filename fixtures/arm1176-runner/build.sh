#!/usr/bin/env bash
set -euo pipefail
src=$(realpath "${1:?usage: build.sh S5LBox-checkout MacOSX10.12.sdk output-directory}")
sdk=$(realpath "${2:?missing SDK}"); out=$(realpath -m "${3:?missing output directory}")
here=$(dirname "$(realpath "$0")")
pin=e2da92f6c8a97bf5a2dec72fc3378e46fc721fc5
mkdir -p "$out"
build=$(mktemp -d "$out/build.XXXXXX")
trap 'rm -rf -- "$build"' EXIT
git -C "$src" archive "$pin" LICENSE core/include core/src/mmu.c core/src/arm/{arm_interp,vfp}.c \
    app/Sources/VMFirmware{Formats.h,Inflate.c} | tar -x -C "$build"
export TMPDIR=$build
"${NASM:-nasm}" -DARMV6 -f bin "$here/../../services/darwin-rune-locale.asm" -o "$build/rune.bin"
xxd -i < "$build/rune.bin" > "$build/rune.inc"
python3 "$here/export-faces.py" > "$build/faces.inc"
clang-19 -target armv6-none-eabi -marm -ffixed-r9 -mfpu=vfp -mfloat-abi=softfp -Os -ffreestanding -ffunction-sections \
    -c "$here/../../services/darwin-armv6-geometry.c" -o "$build/geometry.arm"
clang-19 -target armv6-none-eabi -marm -ffixed-r9 -Os -ffreestanding -ffunction-sections \
    -c "$here/rune.c" -o "$build/rune.arm"
for name in rect_contains_point make_translation maskrune lower; do
    unit=geometry
    if [[ $name == maskrune || $name == lower ]]; then unit=rune; fi
    llvm-objcopy-19 -O binary --only-section=".text.$name" "$build/$unit.arm" "$build/$name.bin"
    xxd -i < "$build/$name.bin" > "$build/$name.inc"
done
for name in memset strlen msg-send host-page-size putchar atoi perror error fork; do
    unit="$here/$name.S"
    if [[ $name == msg-send ]]; then unit="$here/../../services/darwin-armv6-msgsend.S"; fi
    if [[ $name == host-page-size || $name == atoi || $name == error || $name == strlen ]]; then unit="$here/$name.c"; fi
    clang-19 -target armv6-none-eabi -marm -ffixed-r9 -mfpu=vfp -mfloat-abi=softfp -Os -ffreestanding -c "$unit" -o "$build/$name.arm"
    llvm-objcopy-19 -O binary --only-section=.text "$build/$name.arm" "$build/$name.bin"
    xxd -i < "$build/$name.bin" > "$build/$name.inc"
done
# Variadic functions must use the target Darwin ABI. No external helpers or
# unlinked references may escape into a freestanding code-only export.
for name in printf fprintf fwrite; do
    flags=()
    unit=printf
    if [[ $name == fprintf ]]; then flags=(-DSTREAM_FORMAT); fi
    if [[ $name == fwrite ]]; then unit=fwrite; fi
    clang-19 -target armv6-apple-ios2.0 -marm -ffixed-r9 -O2 -ffreestanding -fno-stack-protector \
        -fno-jump-tables "${flags[@]}" -c "$here/$unit.c" -o "$build/$name.o32"
    symbols=$(llvm-nm-19 -g "$build/$name.o32")
    relocs=$(llvm-objdump-19 --macho --reloc "$build/$name.o32")
    if [[ $symbols != "00000000 T _arm_$name" || $relocs == *'Relocation information'* ]]; then
        echo "expected standalone ARM $name at text offset zero" >&2; exit 1
    fi
    llvm-objcopy-19 --dump-section "__TEXT,__text=$build/$name.bin" "$build/$name.o32"
    xxd -i < "$build/$name.bin" > "$build/$name.inc"
done
cp "$build/msg-send.bin" "$out/msg-send.bin"
llvm-nm-19 -g --defined-only "$build/msg-send.arm" "$build/putchar.arm" "$build/perror.arm" | awk '$2=="T" {print "#define OFF_"$3" 0x"$1}' > "$build/guest-offsets.h"
# Link guest calls and literal pools before exporting addresses to the x86 runner.
for name in live term mach foundation cfstring coresurface layer color uikit protocol libgcc armfp crtlink log celestial; do
    unit=live-images; entry=${name}_register; extra=(); fp=()
    if [[ $name == log ]]; then
        unit=../../services/darwin-armv6-log; entry=NSLog
        ro=$(awk '$2=="ARM_LOG_RO" {print $3}' "$here/live-layout.h")
        extra=("--section-start=.rodata=$ro" "--defsym=objc_msgSend=$((dispatch+off))")
    fi
    if [[ $name == color ]]; then
        unit=../../services/darwin-armv6-color; entry=CGColorCreate
        extra=("--defsym=guest_malloc=$(awk '$2=="ARM_MALLOC" {print $3}' "$here/live-layout.h")"
               "--defsym=CGContextSetFillColor=$(awk '$2=="ARM_SET_FILL_COLOR" {print $3}' "$here/live-layout.h")"
               "--defsym=guest_free=$(awk '$2=="ARM_FREE" {print $3}' "$here/live-layout.h")")
    fi
    if [[ $name == libgcc ]]; then
        unit=../../services/darwin-armv6-libgcc; entry=gcc_udivsi3
        fp=(-mfpu=vfp -mfloat-abi=softfp)
    fi
    if [[ $name == armfp ]]; then
        unit=../../services/darwin-armv6-armfp; entry=armfp_floatunsidf
        fp=(-mfpu=vfp -mfloat-abi=softfp)
    fi
    if [[ $name == crtlink ]]; then
        unit=../../services/darwin-armv6-crtlink; entry=crt_lookup
        ro=$(awk '$2=="ARM_CRTLINK_RO" {print $3}' "$here/live-layout.h")
        extra=("--section-start=.rodata=$ro")
    fi
    if [[ $name == term ]]; then unit=termination; fi
    if [[ $name == mach ]]; then
        unit=mach-rpc; entry=mach_task
        clang-19 -target armv6-none-eabi -marm -c "$here/mach-ports.S" -o "$build/ports.arm"
        extra=("$build/ports.arm")
    fi
    if [[ $name == foundation ]]; then
        fp=(-mfpu=vfp -mfloat-abi=softfp -fno-inline-functions)
        unit=../../services/darwin-armv6-foundation; entry=foundation_object
        ro=$(awk '$2=="ARM_FOUNDATION_RO" {print $3}' "$here/live-layout.h")
        state=$(awk '$2=="ARM_FOUNDATION_STATE" {print $3}' "$here/live-layout.h")
        dispatch=$(awk '$2=="ARM_DISPATCH_CODE" {print $3}' "$here/live-layout.h")
        off=$(awk '$2=="OFF_objc_msgSend" {print $3}' "$build/guest-offsets.h")
        extra=("--section-start=.rodata=$ro" "--defsym=foundation_state=$state" "--defsym=objc_msgSend=$((dispatch+off))")
        stream=$(awk '$2=="ARM_STREAM_CODE" {print $3}' "$here/live-layout.h")
        extra+=("--defsym=fs_open=$stream" "--defsym=fs_read=$((stream+8))" "--defsym=fs_close=$((stream+16))")
    fi
    if [[ $name == celestial ]]; then
        unit=../../services/darwin-armv6-celestial; entry=av_queue
        fp=(-mfpu=vfp -mfloat-abi=softfp)
        ro=$(awk '$2=="ARM_CELESTIAL_RO" {print $3}' "$here/live-layout.h")
        extra=("--section-start=.rodata=$ro" "--defsym=objc_msgSend=$((dispatch+off))")
        for symbol in foundation_object foundation_meta foundation_mutable_array foundation_dealloc foundation_on_worker foundation_extra foundation_copy_utf8; do
            va=$(awk -v key="VA_$symbol" '$2==key {print $3}' "$build/foundation-symbols.h")
            extra+=("--defsym=$symbol=$va")
        done
    fi
    if [[ $name == layer ]]; then
        unit=../../services/darwin-armv6-layer; entry=lk_layer
        fp=(-mfpu=vfp -mfloat-abi=softfp)
        ro=$(awk '$2=="ARM_LAYER_RO" {print $3}' "$here/live-layout.h")
        extra=("--section-start=.rodata=$ro" "--defsym=objc_msgSend=$((dispatch+off))")
        for symbol in cs_retain cs_release cs_width; do
            va=$(awk -v key="VA_$symbol" '$2==key {print $3}' "$build/coresurface-symbols.h")
            extra+=("--defsym=$symbol=$va")
        done
        for symbol in foundation_object foundation_meta foundation_alloc_class foundation_dealloc; do
            va=$(awk -v key="VA_$symbol" '$2==key {print $3}' "$build/foundation-symbols.h")
            extra+=("--defsym=$symbol=$va")
        done
    fi
    if [[ $name == uikit ]]; then
        unit=../../services/darwin-armv6-uikit; entry=uikit_application
        fp=(-mfpu=vfp -mfloat-abi=softfp -Oz)
        ro=$(awk '$2=="ARM_UIKIT_RO" {print $3}' "$here/live-layout.h")
        state=$(awk '$2=="ARM_UIKIT_STATE" {print $3}' "$here/live-layout.h")
        exit_fn=$(awk '$2=="VA_term_exit" {print $3}' "$build/term-symbols.h")
        extra=("--section-start=.rodata=$ro" "--defsym=ui_state=$state" "--defsym=term_exit=$exit_fn" "--defsym=objc_msgSend=$((dispatch+off))")
        stret=$(awk '$2=="OFF_objc_msgSend_stret" {print $3}' "$build/guest-offsets.h")
        extra+=("--defsym=objc_msgSend_stret=$((dispatch+stret))")
        for symbol in foundation_object foundation_meta foundation_extra foundation_dealloc foundation_pool fs_bundle foundation_copy_utf8 foundation_mutable_array foundation_run_main foundation_main_pending; do
            va=$(awk -v key="VA_$symbol" '$2==key {print $3}' "$build/foundation-symbols.h")
            extra+=("--defsym=$symbol=$va")
        done
        for symbol in CGColorCreate CGColorRetain CGColorRelease CGColorGetComponents CGColorGetAlpha CGColorSpaceCreateDeviceRGB CGColorSpaceRelease; do
            va=$(awk -v key="VA_$symbol" '$2==key {print $3}' "$build/color-symbols.h")
            extra+=("--defsym=$symbol=$va")
        done
        for symbol in lk_layer lk_new_view_layer lk_drop_view_layer lk_frame lk_set_frame lk_bounds lk_set_surface lk_contents lk_png_ref; do
            va=$(awk -v key="VA_$symbol" '$2==key {print $3}' "$build/layer-symbols.h")
            extra+=("--defsym=$symbol=$va")
        done
    fi
    if [[ $name == cfstring ]]; then
        unit=../../services/darwin-armv6-cfstring; entry=cfstring_class
        ro=$(awk '$2=="ARM_CFSTRING_RO" {print $3}' "$here/live-layout.h")
        extra=("--section-start=.rodata=$ro" "--defsym=objc_msgSend=$((dispatch+off))")
    fi
    if [[ $name == coresurface ]]; then
        unit=../../services/darwin-armv6-coresurface; entry=cs_create
        layout() { awk -v key="$1" '$2==key {print $3}' "$here/live-layout.h"; }
        extra=("--section-start=.rodata=$(layout ARM_CORESURFACE_RO)" "--defsym=cs_slot=$(layout ARM_CORESURFACE_STATE)"
               "--defsym=guest_malloc=$(layout ARM_MALLOC)" "--defsym=guest_free=$(layout ARM_FREE)"
               "--defsym=foundation_integer_fields=$(awk '$2=="VA_foundation_integer_fields" {print $3}' "$build/foundation-symbols.h")"
               "--defsym=cfstring_class=$(awk '$2=="VA_cfstring_class" {print $3}' "$build/cfstring-symbols.h")")
    fi
    if [[ $name == protocol ]]; then
        unit=../../services/darwin-armv6-protocol; entry=objc_protocol_class
        ro=$(awk '$2=="ARM_PROTOCOL_RO" {print $3}' "$here/live-layout.h")
        slot=$(awk '$2=="ARM_PROTOCOL_SLOT" {print $3}' "$here/live-layout.h")
        extra=("--section-start=.rodata=$ro" "--defsym=registered_protocol=$slot" "--defsym=objc_msgSend=$((dispatch+off))")
    fi
    clang-19 -target armv6-none-eabi -marm -ffixed-r9 -Os -ffreestanding -fno-unwind-tables -fno-stack-protector \
        "${fp[@]}" -c "$here/$unit.c" -o "$build/$name.arm"
    base=$(awk -v key="ARM_${name^^}_CODE" '$2 == key {print $3}' "$here/live-layout.h")
    ld.lld-19 -m armelf -Ttext="$base" -e "$entry" "$build/$name.arm" "${extra[@]}" -o "$build/$name.elf"
    llvm-objcopy-19 -O binary --only-section=.text "$build/$name.elf" "$build/$name.bin"
    xxd -i < "$build/$name.bin" > "$build/$name.inc"
    llvm-nm-19 -g --defined-only "$build/$name.elf" | awk '$2=="T" || $2=="R" {print "#define VA_"$3" 0x"$1}' > "$build/$name-symbols.h"
    if [[ $name == foundation || $name == layer || $name == uikit || $name == cfstring || $name == protocol || $name == coresurface || $name == crtlink || $name == log || $name == celestial ]]; then
        llvm-objcopy-19 --dump-section .rodata="$build/$name-ro.bin" "$build/$name.elf"
        xxd -i < "$build/$name-ro.bin" > "$build/$name-ro.inc"
    fi
done
# Link private adapter tests to this build, without publishing a UIKit import.
awk '$2=="VA_uikit_window_seat" || $2=="VA_uikit_dispatch_one" {print substr($2,4)" = "$3";"}' "$build/uikit-symbols.h" > "$out/uikit-seat.ld"
awk '$2=="VA_foundation_run_main" {print substr($2,4)" = "$3";"}' "$build/foundation-symbols.h" >> "$out/uikit-seat.ld"
flags=(-target x86_64-apple-macos10.12 -isysroot "$sdk" -I"$build/core/include" -I"$build" -std=c11 -Os
       -ffreestanding -fno-stack-protector -fno-jump-tables)
if [[ ${ARM_EXEC_TRACE:-0} == 1 ]]; then flags+=(-DSPACE_ARM_EXEC_TRACE); fi
clang-19 "${flags[@]}" -fhosted -msse4.1 -fno-math-errno -ffp-contract=off \
    -include "$here/vfp-host.h" -c "$build/core/src/arm/vfp.c" -o "$build/vfp.o"
clang-19 -target x86_64-apple-macos10.12 -c "$here/linked-traps.S" -o "$build/linked-traps.o"
clang-19 "${flags[@]}" -mno-stack-arg-probe -c "$build/app/Sources/VMFirmwareInflate.c" -o "$build/inflate.o"
for unit in "$build/core/src/mmu.c" "$build/core/src/arm/arm_interp.c" "$here/../../services/darwin-armv6-macho.c" "$here/../../services/darwin-armv6-objc1.c" "$here/runner.c"; do
    clang-19 "${flags[@]}" -c "$unit" -o "$build/$(basename "$unit" .c).o"
done
ld64.lld-19 -arch x86_64 -pie -dead_strip -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$build"/*.o -lSystem -o "$out/runner.macho"
clang-19 "${flags[@]}" -DSPACE_ARM_TRANSLATOR_V1 -c "$here/runner.c" -o "$build/runner.o"
ld64.lld-19 -arch x86_64 -pie -dead_strip -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$build"/*.o -lSystem -o "$build/translator.macho"
{ printf 'SPARMv1\0'; cat "$build/translator.macho"; } > "$out/arm1176-v1.translator"
cp "$build/LICENSE" "$out/S5LBox-LICENSE"
