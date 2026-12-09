#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"
for variant in main worker retire weak-observer weak-runtime bundle-worker xml-worker xml-checksums-worker xml-ax-worker xml-xar-worker xml-event-file-worker; do
    source=$variant; if [[ $variant == main || $variant == worker ]]; then source=readers; fi
    flag=0; if [[ $variant == worker ]]; then flag=1; fi
    defines=(-DWORKER=$flag)
    libs=(-framework Foundation -lobjc -lSystem)
    case $variant in
        weak-runtime) libs=(-lobjc -lSystem);;
        bundle-worker|xml-worker|xml-checksums-worker) libs=(-lobjc -framework Foundation -lSystem);;
        xml-xar-worker) source=xml-worker; defines+=(-DXML_XAR); libs=(-lobjc -framework Foundation -lSystem -lxar);;
        xml-ax-worker)
            source=xml-worker; defines+=(-DXML_AX)
            libs=(-no_implicit_dylibs -lobjc -framework CoreFoundation -framework Foundation -lSystem -framework ApplicationServices);;
        xml-event-file-worker)
            source=xml-worker; defines+=(-DXML_EVENT_FILE -Wno-deprecated-declarations)
            libs=(-no_implicit_dylibs -lobjc -framework Foundation -lSystem -framework CoreServices -framework Carbon);;
    esac
    if [[ $variant == xml-checksums-worker ]]; then
        source=xml-worker; defines+=(-DXML_CHECKSUMS); libs+=(-lz.1)
    fi
    clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" "${defines[@]}" -fblocks -fno-objc-arc \
        -fno-objc-exceptions -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
        -Os -Wall -Wextra -Werror -c "$here/$source.m" -o "$out/$variant.o"
    ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
        "$out/$variant.o" "${libs[@]}" -o "$out/$variant.macho"
    cmp "$out/$variant.macho" "$here/$variant.macho"
done
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/bundle-worker.o" -needed_framework IOKit -lobjc -framework Foundation -lSystem -o "$out/unused-iokit.macho"
cmp "$out/unused-iokit.macho" "$here/unused-iokit.macho"
for variant in bundle-worker xml-worker xml-checksums-worker xml-ax-worker xml-event-file-worker; do
    dylibs=(/usr/lib/libobjc.A.dylib)
    if [[ $variant == xml-ax-worker ]]; then dylibs+=(/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation); fi
    dylibs+=(/System/Library/Frameworks/Foundation.framework/Versions/C/Foundation /usr/lib/libSystem.B.dylib)
    if [[ $variant == xml-checksums-worker ]]; then dylibs+=(/usr/lib/libz.1.dylib); fi
    if [[ $variant == xml-ax-worker ]]; then dylibs+=(/System/Library/Frameworks/ApplicationServices.framework/Versions/A/ApplicationServices); fi
    if [[ $variant == xml-event-file-worker ]]; then
        dylibs+=(/System/Library/Frameworks/CoreServices.framework/Versions/A/CoreServices /System/Library/Frameworks/Carbon.framework/Versions/A/Carbon)
    fi
    llvm-objdump-19 --macho --dylibs-used "$out/$variant.macho" | awk 'NR > 1 {print $1}' | cmp - <(printf '%s\n' "${dylibs[@]}")
done
llvm-objdump-19 --macho --bind --lazy-bind "$out/xml-checksums-worker.macho" |
    awk '$NF ~ /^(_CC_|_crc32$|_adler32$)/ {print $(NF-1), $NF}' | LC_ALL=C sort |
    cmp - <(printf '%s\n' 'libSystem _CC_SHA1_Final' 'libSystem _CC_SHA1_Init' 'libSystem _CC_SHA1_Update' 'libz _adler32' 'libz _crc32')
llvm-objdump-19 --macho --bind --lazy-bind "$out/xml-ax-worker.macho" |
    awk '$NF ~ /^(_AX|_CF|_CG)/ {print $(NF-1), $NF}' | LC_ALL=C sort |
    cmp - <(printf '%s\n' 'ApplicationServices _AXIsProcessTrustedWithOptions' 'ApplicationServices _AXValueCreate' \
        'ApplicationServices _AXValueGetTypeID' 'ApplicationServices _AXValueGetValue' 'ApplicationServices _CGRectIntersection' \
        'CoreFoundation _CFGetTypeID' 'CoreFoundation _CFRelease')
llvm-objdump-19 --macho --bind --lazy-bind "$out/xml-event-file-worker.macho" |
    awk 'NF >= 2 && $(NF-1) ~ /^(Carbon|CoreServices)$/ {print $(NF-1), $NF}' | LC_ALL=C sort |
    cmp - <(printf '%s\n' 'Carbon _CreateEvent' 'Carbon _GetEventParameter' 'Carbon _ReleaseEvent' \
        'Carbon _SetEventParameter' 'CoreServices _FSGetCatalogInfo' 'CoreServices _FSPathMakeRef')
