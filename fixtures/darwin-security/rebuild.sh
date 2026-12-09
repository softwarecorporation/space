#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"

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

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -Wno-deprecated-declarations -fblocks -fno-objc-arc -fno-objc-exceptions \
    -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
    -c "$here/security-worker.m" -o "$out/security-worker.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/security-worker.o" -lobjc -framework Foundation -framework CoreFoundation \
    -framework Security -lSystem -o "$out/security-worker.macho"
cmp "$out/security-worker.macho" "$here/security-worker.macho"
llvm-objdump-19 --macho --bind --lazy-bind "$out/security-worker.macho" |
    awk '$1 == "__DATA" && $(NF-1) == "Security" {print $NF}' | LC_ALL=C sort |
    cmp - <(printf '%s\n' _AuthorizationCopyRights _AuthorizationCreate _AuthorizationExecuteWithPrivileges \
        _AuthorizationFree _AuthorizationFreeItemSet _SecDigestTransformCreate _SecTransformExecute \
        _SecTransformSetAttribute _kSecDigestSHA1 _kSecTransformInputAttributeName)

for client in code-requirement signing-info static-validity stream-group verify-group verify-group-worker; do
    source=$client; flags=()
    if [[ $client == verify-group-worker ]]; then
        source=verify-group; flags=(-DVERIFY_GROUP_WORKER -fblocks -fno-objc-exceptions)
    fi
    clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror \
        -fno-stack-protector -fno-objc-arc -fno-objc-convert-messages-to-runtime-calls \
        "${flags[@]}" -c "$here/$source.m" -o "$out/$client.o"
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
