#!/usr/bin/env bash
# Build Space's guest libraries and return their boot records in darwin_providers.
compile_darwin_in_provider() {
  local src_in=$1 entry=$2 out_obj=$3 name=$4 in_bin inaug_dir
  in_bin=${IN:-}
  if [[ -z $in_bin ]]; then
    source "$script_dir/inauguration-dir.sh"
    inaug_dir="$(inauguration_dir "$space_dir")" || return
    in_bin="$inaug_dir/in-cli/target/release/in"
    [[ -x $in_bin ]] || cargo build --release -q --manifest-path "$inaug_dir/in-cli/Cargo.toml" >&2 || return
  fi
  "$in_bin" compile --path "$src_in" --entry "$entry" \
    --target native --target-triple x86_64-unknown-none --linkage static-lib \
    --out "$out_obj" >/dev/null || { echo "Failed to compile Darwin provider: $name" >&2; return 1; }
  printf '%s\n' "$out_obj"
}

build_darwin_providers() {
  local out=$1 script_dir space_dir services in_bin inaug_dir spec name src base abi pic opt limit body defines image obj
  script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
  space_dir="$(dirname "$script_dir")"
  services="$space_dir/services"
  darwin_providers=()
  for spec in 21:libsystem 22:coregraphics 23:foundation ${EXPAT_DIR:+23:foundation-xml} 24:libobjc 27:appkit \
              28:applicationservices 29:corefoundation 30:carbon 31:coreservices 33:quartzcore 35:iokit 40:systemconfiguration 41:webkit; do
    name=${spec#*:}
    src="$services/darwin-$name"
    image="$out/$name.bin"
    base=; opt=-Os; limit=4096; body=(); defines=(); obj=
    case "$name" in
      libsystem) base=0; limit=$((15 * 4096)) # final locale page is appended below
        # Extended RX body follows libobjc's count page; old kernels refuse its size.
        echo 'SECTIONS { .gcd_tag 4080 : { *(.gcd_tag) } } INSERT AFTER .header; ASSERT(provider_image_size >= 12288, "SYS2 requires two body pages")' > "$out/libsystem-tag.ld" || return
        python3 "$services/../scripts/pack-alphanumeric.py" "$services/darwin-alphanumeric.inc" > "$out/darwin-alphanumeric-packed.h" || return
        body=(-I"$out" -Wl,-T,"$out/libsystem-tag.ld",--defsym,provider_body=0x173000) ;; # relative to 0x50000000
      libobjc) base=0x50003000; body=(-Wl,--defsym,provider_body=0x50163000); limit=65536 ;;
      foundation|foundation-xml) base=0x50002000; opt=-Oz; body=(-Wl,--defsym,provider_body=0x500e0000); limit=$((4096 + 65536))
        if [[ $name == foundation-xml ]]; then
          src="$services/darwin-foundation"; defines=(-DSPACE_FOUNDATION_XML=1)
          # Scalar copies keep the XML variant inside the same 16 RX pages.
          body+=(-fno-slp-vectorize)
        fi
        image="$out/$name.elf"
        # Keep plain Foundation below the extended CoreFoundation mapping boundary.
        body+=(-mtune=nehalem -fno-jump-tables -Wl,-plugin-opt=-enable-ipra)
        body+=(-flto=thin -ffunction-sections -fdata-sections -Wl,--oformat,elf64-x86-64,--gc-sections,--undefined=string_class) ;;
      appkit) base=0x50004000; opt=-Oz; body=(-Wl,--defsym,provider_body=0x50182000); limit=$((39 * 4096))
        defines=(-DSPACE_NIB_STARTUP_PLAN=1)
        body+=("$services/darwin-nib-reader.c" "$services/darwin-nib-memory.c")
        if [[ -n ${ZLIB_DIR:-} ]]; then defines+=(-DSPACE_APPKIT_CATALOG=1); fi
        # Keep the archive walkers out of line in both fixed-size RX variants.
        image="$out/appkit.elf"
        body+=(-flto -fno-inline-functions -ffunction-sections -fdata-sections -Wl,--oformat,elf64-x86-64,--gc-sections,--undefined=app_class)
        body+=(-Wl,-plugin-opt=-enable-lto-internalization=false)
        body+=(-mtune=nehalem -fno-jump-tables -Wl,-plugin-opt=-enable-machine-outliner=always,-plugin-opt=-enable-ipra)
        python3 "$services/../scripts/pack-ttf-asset.py" tabular-advances "$services/../assets/fonts/SpaceSans.ttf" -o "$out/tabular-advances.bin" || return ;;
      corefoundation) base=0x500d0000; opt=-Oz; limit=65536
        image="$out/corefoundation.elf"
        body+=(-mtune=nehalem -fno-jump-tables -flto -Wl,--oformat,elf64-x86-64,-plugin-opt=-enable-machine-outliner=always,-plugin-opt=-enable-ipra)
        if [[ -n ${ZLIB_DIR:-} ]]; then
          defines+=(-DSPACE_CF_CATALOG=1)
          body+=(-I"$ZLIB_DIR" "$services/darwin-asset-catalog.c" "$services/darwin-catalog-imports.c")
        fi ;;
      applicationservices) base=0x50006000; body=(-Wl,--defsym,provider_tag=0x50006ffc)
        obj=$(compile_darwin_in_provider "$src.in" CopyProcessName "$out/$name-body.o" "$name") || return ;;
      carbon) base=0x50009000; opt=-Oz; limit=8192; body=(-Wl,--defsym,provider_body=0x50181000) ;;
      coreservices) base=0x5000b000; opt=-Oz ;;
      quartzcore) base=0x5004c000; body=(-Wl,--defsym,provider_tag=0x5004cffc)
        obj=$(compile_darwin_in_provider "$src.in" trans_init "$out/$name-body.o" "$name") || return ;;
      iokit) base=0x5004d000
        obj=$(compile_darwin_in_provider "$src.in" IODataQueueDequeue "$out/$name-body.o" "$name") || return ;;
    esac
    if [[ -n $base ]]; then
      abi="$src.S"; pic=-fno-pic
      # Bash 3.2 treats empty arrays as unset under nounset.
      if [[ -f $src.asm ]]; then
        "${NASM:-nasm}" ${defines[@]+"${defines[@]}"} -I "$services/" -I "$out/" -f elf64 "$src.asm" -o "$out/$name-abi.o"
        abi="$out/$name-abi.o"; pic=-fpie
      fi
      "${CLANG:-clang}" -target x86_64-linux-gnu -fuse-ld=bfd -std=c11 "$opt" -Wall -Wextra -Werror \
        -ffreestanding "$pic" -fno-stack-protector -mno-red-zone -nostdlib -static \
        ${defines[@]+"${defines[@]}"} ${body[@]+"${body[@]}"} -Wl,"--build-id=none,--defsym,provider_base=$base,--defsym,provider_limit=$limit,-T,$services/darwin-provider.ld" \
        "$abi" "${obj:-$src.c}" -o "$image" || { echo "Failed to build Darwin provider: $name" >&2; return 1; }
      if [[ $image != "$out/$name.bin" ]]; then
        objcopy -O binary -j .header -j .body "$image" "$out/$name.bin" || return
      fi
      if [[ $name == libsystem ]]; then
        "${NASM:-nasm}" -f bin "$services/darwin-rune-locale.asm" -o "$out/rune-locale.bin" || return
        cat "$out/rune-locale.bin" >> "$out/$name.bin" || return
      fi
    else
      "${NASM:-nasm}" -I "$services/" -f bin "$src.asm" -o "$out/$name.bin"
    fi
    if [[ $name != foundation || -z ${EXPAT_DIR:-} ]]; then darwin_providers+=("${spec%%:*}:$out/$name.bin"); fi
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
    bash "$(dirname "${BASH_SOURCE[0]}")/build-darwin-xml.sh" "$out/xml.bin"
    darwin_providers+=("37:$out/xar.bin" "43:$out/xml.bin")
  fi
  if [[ -n ${ZLIB_DIR:-} ]]; then
    bash "$(dirname "${BASH_SOURCE[0]}")/build-darwin-zlib.sh" "$out/zlib.bin"
    darwin_providers+=("38:$out/zlib.bin")
  fi
  if [[ -n ${MBEDTLS_DIR:-} ]]; then
    bash "$(dirname "${BASH_SOURCE[0]}")/build-darwin-security.sh" "$out/security.bin" "$out/commoncrypto.bin"
    darwin_providers+=("39:$out/security.bin" "42:$out/commoncrypto.bin")
  fi
  if [[ -n ${LIBUNWIND_DIR:-} ]]; then
    bash "$(dirname "${BASH_SOURCE[0]}")/build-darwin-unwind.sh" "$out/unwind.bin" || return
    darwin_providers+=("44:$out/unwind.bin")
  fi
}
