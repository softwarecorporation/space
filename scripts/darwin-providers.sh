#!/usr/bin/env bash
build_darwin_appkit() {
  local out=$1 scripts
  scripts=$(dirname "${BASH_SOURCE[0]}")
  python3 "$scripts/pack-ttf-asset.py" tabular-advances "$scripts/../assets/fonts/SpaceSans.ttf" -o "$out/tabular-advances.bin" || return
  "${NASM:-nasm}" -I "$scripts/../services/" -I "$out/" -f bin "$scripts/../services/darwin-appkit.asm" -o "$out/appkit.bin"
}

# Build Space's guest libraries and return their boot records in darwin_providers.
build_darwin_providers() {
  local out=$1 services spec name src base abi pic opt limit body
  services="$(dirname "${BASH_SOURCE[0]}")/../services"
  darwin_providers=()
  for spec in 21:libsystem 22:coregraphics 23:foundation 24:libobjc 27:appkit \
              28:applicationservices 29:corefoundation 30:carbon 31:coreservices 33:quartzcore 35:iokit 40:systemconfiguration 41:webkit; do
    name=${spec#*:}
    src="$services/darwin-$name"
    base=; opt=-Os; limit=4096; body=()
    case "$name" in
      libsystem) base=0 ;; # position-independent entry and export offsets
      foundation) base=0x50002000; body=(-Wl,--defsym,provider_body=0x500e0000); limit=65536 ;;
      corefoundation) base=0x500d0000; opt=-Oz; limit=65536 ;;
      carbon) base=0x50009000 ;;
      coreservices) base=0x5000b000 ;;
      iokit) base=0x5004d000 ;;
    esac
    if [[ -n $base ]]; then
      abi="$src.S"; pic=-fno-pic
      if [[ -f $src.asm ]]; then
        "${NASM:-nasm}" -I "$services/" -f elf64 "$src.asm" -o "$out/$name-abi.o"
        abi="$out/$name-abi.o"; pic=-fpie
      fi
      "${CLANG:-clang}" -target x86_64-linux-gnu -fuse-ld=bfd -std=c11 "$opt" -Wall -Wextra -Werror \
        -ffreestanding "$pic" -fno-stack-protector -mno-red-zone -nostdlib -static \
        "${body[@]}" -Wl,"--build-id=none,--defsym,provider_base=$base,--defsym,provider_limit=$limit,-T,$services/darwin-provider.ld" \
        "$abi" "$src.c" -o "$out/$name.bin"
    elif [[ $name == appkit ]]; then
      build_darwin_appkit "$out" || return
    else
      "${NASM:-nasm}" -I "$services/" -f bin "$src.asm" -o "$out/$name.bin"
    fi
    darwin_providers+=("${spec%%:*}:$out/$name.bin")
  done
  if [[ -n ${MQUICKJS_DIR:-} ]]; then
    bash "$(dirname "${BASH_SOURCE[0]}")/build-darwin-javascriptcore.sh" "$MQUICKJS_DIR" "$out/javascriptcore.bin"
    darwin_providers+=("32:$out/javascriptcore.bin")
  fi
  if [[ -n ${BZIP2_DIR:-} ]]; then
    bash "$(dirname "${BASH_SOURCE[0]}")/build-darwin-bzip2.sh" "$BZIP2_DIR" "$out/bzip2.bin"
    darwin_providers+=("36:$out/bzip2.bin")
  fi
  if [[ -n ${EXPAT_DIR:-} ]]; then
    bash "$(dirname "${BASH_SOURCE[0]}")/build-darwin-xar.sh" "$out/xar.bin"
    darwin_providers+=("37:$out/xar.bin")
  fi
  if [[ -n ${ZLIB_DIR:-} ]]; then
    bash "$(dirname "${BASH_SOURCE[0]}")/build-darwin-zlib.sh" "$out/zlib.bin"
    darwin_providers+=("38:$out/zlib.bin")
  fi
  if [[ -n ${MBEDTLS_DIR:-} ]]; then
    bash "$(dirname "${BASH_SOURCE[0]}")/build-darwin-security.sh" "$out/security.bin" "$out/commoncrypto.bin"
    darwin_providers+=("39:$out/security.bin" "42:$out/commoncrypto.bin")
  fi
}
