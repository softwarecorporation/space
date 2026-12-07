#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror -fno-stack-protector -fno-objc-arc \
    -c "$here/digest.m" -o "$out/digest.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/digest.o" -framework Security -framework CoreFoundation -lSystem -lobjc -o "$out/digest.macho"
cmp "$out/digest.macho" "$here/digest.macho"

# ExecuteWithPrivileges is deliberately exercised to check its denial status.
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror \
    -Wno-deprecated-declarations -fno-stack-protector -c "$here/authorization.c" -o "$out/authorization.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/authorization.o" -framework Security -lSystem -o "$out/authorization.macho"
cmp "$out/authorization.macho" "$here/authorization.macho"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror \
    -fno-stack-protector -fno-objc-arc -fno-objc-convert-messages-to-runtime-calls \
    -c "$here/code-requirement.m" -o "$out/code-requirement.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/code-requirement.o" -framework Security -framework CoreFoundation -framework Foundation \
    -lobjc -lSystem -o "$out/code-requirement.macho"
cmp "$out/code-requirement.macho" "$here/code-requirement.macho"
