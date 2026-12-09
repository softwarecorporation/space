#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: check.sh SDK source-built-kernel providers-dir output-dir}
kernel=${2:?missing kernel}
providers=${3:?missing providers}
out=${4:?missing output directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror \
  -fblocks -fno-stack-protector -c "$here/beep.m" -o "$out/beep.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
  "$out/beep.o" -framework AppKit -lSystem -o "$out/beep.macho"
python3 "$here/../../scripts/pack-sci-image.py" "$kernel" "$out/probe.bin" \
  "20:$out/beep.macho" "21:$providers/libsystem.bin" "24:$providers/libobjc.bin" "27:$providers/appkit.bin"
python3 "$here/check.py" "$out/probe.bin" "$out"
