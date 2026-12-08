#!/usr/bin/env bash
# Produces libspacecar.a for the SDK client or a modal renderer; no host zlib.
set -euo pipefail
sdk=$(realpath "${1:?usage: build-reader.sh MacOSX10.12.sdk output-directory}")
out=$(realpath -m "${2:?}"); here=$(dirname "$(realpath "$0")"); root=$(realpath "$here/../..")
src="$out/car-zlib"; mkdir -p "$src"
git -C "${ZLIB_DIR:-$root/.amp/in/orb-backup/zlib}" archive da607da739fa6047df13e66a2af6b8bec7c2a498 \
    LICENSE zlib.h zconf.h zutil.{c,h} inflate.{c,h} inffast.{c,h} inftrees.{c,h} inffixed.h crc32.{c,h} adler32.c | tar -x -C "$src"
flags=(-target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -std=c11 -fno-stack-protector -D_FORTIFY_SOURCE=0 -DZ_SOLO -I"$src")
objects=()
for unit in adler32 crc32 inflate inffast inftrees zutil; do
    clang-19 "${flags[@]}" -c "$src/$unit.c" -o "$src/$unit.o"
    objects+=("$src/$unit.o")
done
clang-19 "${flags[@]}" -Wall -Wextra -Werror -c "$root/services/darwin-asset-catalog.c" -o "$out/spacecar.o"
llvm-ar-19 rcs "$out/libspacecar.a" "$out/spacecar.o" "${objects[@]}"
