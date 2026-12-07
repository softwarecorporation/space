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

for client in code-requirement signing-info static-validity stream-group verify-group; do
    clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror \
        -fno-stack-protector -fno-objc-arc -fno-objc-convert-messages-to-runtime-calls \
        -c "$here/$client.m" -o "$out/$client.o"
    ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
        "$out/$client.o" -framework Security -framework CoreFoundation -framework Foundation \
        -lobjc -lSystem -o "$out/$client.macho"
    cmp "$out/$client.macho" "$here/$client.macho"
done

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror \
    -fno-stack-protector -c "$here/key-import.c" -o "$out/key-import.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/key-import.o" -framework Security -framework CoreFoundation -lSystem -o "$out/key-import.macho"
cmp "$out/key-import.macho" "$here/key-import.macho"
openssl pkey -pubin -in "$here/dsa-public.pem" -outform DER -out "$out/dsa-public.der"
cmp "$out/dsa-public.der" "$here/dsa-public.der"

# The negative signature is a real signature by the same key over the archive, not the digest.
openssl dgst -sha1 -binary "$here/verify-archive.zip" | openssl dgst -sha1 \
    -verify "$here/verify-public.pem" -signature "$here/verify-signature.der"
openssl dgst -sha1 -verify "$here/verify-public.pem" -signature "$here/verify-single.der" "$here/verify-archive.zip"
