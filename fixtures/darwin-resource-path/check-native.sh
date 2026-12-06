#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd -P)
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
for mode in atlas cover; do
    contents="$stage/$mode/Reader.app/Contents"
    mkdir -p "$contents/MacOS"
    cp "$here/resource-path.macho" "$contents/MacOS/Reader"
    printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Reader</string><key>CFBundlePackageType</key><string>APPL</string></dict></plist>' > "$contents/Info.plist"
    bash "$here/resources.sh" "$contents/Resources" "$mode"
    root=$(cd "$contents/Resources" && pwd -P)
    client=${root%/Resources}/MacOS/Reader
    other=atlas; if [[ $mode = atlas ]]; then other=cover; fi
    "$client" "$mode" "$root"
    rc=0; "$client" "$other" "$root" || rc=$?
    [[ $rc = 2 ]]
    "$client" "$mode" "$root"
done
