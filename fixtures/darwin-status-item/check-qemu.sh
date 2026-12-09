#!/usr/bin/env bash
# Reuse the current kernel and already built catalog providers.
set -euo pipefail
here=$(dirname "$(realpath "$0")"); root=$(realpath "$here/../..")
sdk=${1:?SDK}; car=${2:?release Assets.car}; kernel=${3:?ACX1 kernel}; p=${4:?catalog providers}; out=${5:?output directory}
bash "$here/build.sh" "$sdk" "$car" "$out"
providers=("20:$out/StatusProbe.app" "21:$p/libsystem.bin" "23:$p/foundation.bin" "24:$p/libobjc.bin"
           "27:$p/appkit.bin" "29:$p/corefoundation.bin")
for variant in release no-codec omitted; do
  select=(--bundle-resource Assets.car); codec=("38:$p/zlib.bin"); mode=present
  if [[ $variant == no-codec ]]; then codec=(); mode=missing; fi
  if [[ $variant == omitted ]]; then select=(); mode=missing; fi
  python3 "$root/scripts/pack-sci-image.py" "${select[@]}" "$kernel" "$out/$variant.bin" "${providers[@]}" "${codec[@]}"
  python3 "$here/check.py" "$out/$variant.bin" "$mode" "$out/$variant.log"
done
