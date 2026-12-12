#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -fno-objc-arc \
    -O2 -Wall -Wextra -Werror -c "$here/app-notifications.m" -o "$out/app-notifications.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/app-notifications.o" -framework AppKit -lobjc -lSystem -o "$out/app-notifications.macho"
llvm-objdump-19 --macho --bind "$out/app-notifications.macho" | awk '
    BEGIN {
        seen["_NSApplicationDidBecomeActiveNotification"] = 0
        seen["_NSApplicationWillTerminateNotification"] = 0
        seen["_NSWorkspaceRecycleOperation"] = 0
        seen["_NSWorkspaceWillPowerOffNotification"] = 0
        seen["_NSWorkspaceDidMountNotification"] = 0
        seen["_NSWorkspaceDidRenameVolumeNotification"] = 0
        seen["_NSWorkspaceDidUnmountNotification"] = 0
    }
    $7 in seen {
        seen[$7]++
        if ($1 != "__DATA" || ($2 != "__got" && $2 != "__const") ||
            $4 != "pointer" || $5 != 0 || $6 != "AppKit") {
            print "Unexpected AppKit binding:", $0 > "/dev/stderr"
            failed = 1
        }
    }
    END {
        for (name in seen) if (!seen[name]) {
            print "Missing AppKit binding:", name > "/dev/stderr"
            failed = 1
        }
        exit failed
    }'
cmp "$out/app-notifications.macho" "$here/app-notifications.macho"
