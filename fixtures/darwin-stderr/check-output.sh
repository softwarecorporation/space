#!/usr/bin/env bash
set -euo pipefail
client=${1:?usage: bash check-output.sh /path/to/executable capture-directory}
out=${2:?missing capture-directory}
mkdir -p "$out"
printf 'Darwin stderr: PASS\n' > "$out/expected.stdout"
printf 'E\000\200R\377\n' > "$out/expected.stderr"
printf '%s\n' 'Applying version 4294967295.12 patch...' '  Modified data (0754)' >> "$out/expected.stderr"
for launch in 1 2; do
    "$client" "$out/expected.stdout" > "$out/$launch.stdout" 2> "$out/$launch.stderr"
    cmp "$out/expected.stdout" "$out/$launch.stdout"
    cmp "$out/expected.stderr" "$out/$launch.stderr"
done
