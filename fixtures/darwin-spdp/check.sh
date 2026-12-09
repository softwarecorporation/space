#!/usr/bin/env bash
# IN must be the explicit source-built compiler for this Space checkout.
set -euo pipefail
: "${IN:?set IN to the Inauguration compiler}"
out=$(realpath -m "${1:?usage: bash check.sh output-directory}")
here=$(dirname "$(realpath "$0")")
root=$(realpath "$here/../..")
mkdir -p "$out"
# Link declarations only. Space builds and supplies the implementation below.
cat > "$out/libSystem.tbd" <<'TBD'
--- !tapi-tbd-v2
archs: [ x86_64 ]
platform: macosx
install-name: '/usr/lib/libSystem.B.dylib'
exports:
  - archs: [ x86_64 ]
    symbols: [ dyld_stub_binder, _read, _write, __NSConcreteStackBlock, _dispatch_get_global_queue, _dispatch_async ]
...
TBD
clang-19 -Os -Wall -Wextra -Werror -fblocks -target x86_64-apple-macos10.12 -c "$here/client.c" -o "$out/client.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 "$out/client.o" "$out/libSystem.tbd" -o "$out/client.macho"
source "$root/scripts/darwin-providers.sh"
build_darwin_providers "$out"
kernel=$(bash "$root/scripts/select-kernel.sh" "$out")
python3 "$root/scripts/pack-sci-image.py" "$kernel" "$out/image.bin" "20:$out/client.macho" "21:$out/libsystem.bin"
python3 "$here/check-qemu.py" "$out/image.bin" "$out"
