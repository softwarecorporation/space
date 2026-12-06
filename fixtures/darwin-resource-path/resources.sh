#!/usr/bin/env bash
set -euo pipefail
dir=${1:?usage: bash resources.sh Resources-directory atlas|cover|both}
case ${2-} in atlas|cover|both) ;; *) exit 64 ;; esac
mkdir -p "$dir"
if [[ $2 != cover ]]; then printf 'AT\000\377\201LAS' > "$dir/Atlas.bin"; fi
if [[ $2 != atlas ]]; then printf 'CO\222VER\000\376' > "$dir/Cover.map"; fi
printf 'Ed.1948\n' > "$dir/Credits.txt"
