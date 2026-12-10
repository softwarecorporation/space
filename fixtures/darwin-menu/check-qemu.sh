#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash check-qemu.sh SDK Spectacle-1.2.nib source-built-kernel.bin output-directory}
nib=${2:?missing original release nib}; kernel=${3:?missing kernel}; out=${4:?missing output-directory}
here=$(dirname "$(realpath "$0")"); root=$(realpath "$here/../..")
hash=$(sha256sum "$nib"); [[ ${hash%% *} == 05db1252c7787601fbeed032835166ca0a97731317f760587c3509e57efb1e5e ]]
mkdir -p "$out/providers"; out=$(realpath "$out")
bash "$here/rebuild.sh" "$sdk" "$out"
python3 "$here/../darwin-application-main/connected-nib.py" "$nib" header > "$out/expected.h"
TMPDIR="$out" clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -fno-stack-protector -fobjc-arc -fno-objc-exceptions -I"$out" -c "$here/loaded.m" -o "$out/loaded.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" "$out/loaded.o" \
    -framework AppKit -framework Foundation -lobjc -lSystem -o "$out/loaded.macho"
clang -std=c11 -Os -fPIC -shared -DSPACE_NIB_MENU_PROJECTION "$root/services/darwin-nib-reader.c" -o "$out/reader.so"
python3 "$here/check-reader.py" "$out/reader.so" "$nib"
source "$root/scripts/darwin-providers.sh"; build_darwin_providers "$out/providers"
p="$out/providers"
for suite in menu loaded state; do
    dir=$out; if [[ $suite != menu ]]; then dir="$out/$suite"; fi
    app="$dir/MenuProbe.app/Contents"
    mkdir -p "$app/MacOS" "$app/Resources"
    cp "$here/Info.plist" "$app/Info.plist"; cp "$out/$suite.macho" "$app/MacOS/MenuProbe"
    cp "$nib" "$app/Resources/Commands.nib"; cmp "$nib" "$app/Resources/Commands.nib"
    python3 "$root/scripts/pack-sci-image.py" "$kernel" "$dir/guest.bin" "20:$dir/MenuProbe.app" \
        "21:$p/libsystem.bin" "23:$p/foundation.bin" "24:$p/libobjc.bin" "27:$p/appkit.bin" "29:$p/corefoundation.bin"
    python3 - "$dir" "$suite" <<'PY'
import os, select, subprocess, sys, time
from pathlib import Path

out = Path(sys.argv[1]); path = '/Applications/MenuProbe.app/Contents/Resources/Commands.nib'
exit0 = 'darwin: process exit 0'; refused = 'darwin: process exit 127'
model = ['menu: ownership and action PASS', exit0]
quit = ['menu: UID 14, source index 32 of 33, item UID 142, target UID 2', 'Spectacle Status Item',
        'Quit Spectacle', 'terminate:', 'menu: will terminate', exit0]
cases = [('model', model), ('duplicate', [refused]), ('range', [refused]),
         ('delegate', ['menu: will terminate', exit0]),
         ('delegate-later', ['menu: delegate requested later', refused]),
         ('delegate-sync', ['menu: cancellation returned without notification', 'menu: delegate approved',
                            'menu: observer and delegate each received will terminate', exit0]),
         (path + ' absentOutlet', ['darwin: process exit 8']), (path + ' statusItemMenu', quit),
         ('launch', [refused]), (path + ' statusItemMenu', quit), ('model', model)]
if sys.argv[2] == 'state':
    state = ['menu state: signed tag, disabled and separator suppression, nested ownership and sender identity PASS', exit0]
    archive = ['menu archive: 2 menus, 35 ordered items, 10 separators, 3 negative tags, 1 submenu action, 24 unbound commands', exit0]
    shortcuts = ['menu shortcuts: independent defaults, copied keys, replacement and teardown PASS', exit0]
    cases = [('shortcuts', shortcuts), ('model', state), ('shared', [refused]), ('set-cycle', [refused]), ('insert-cycle', [refused]),
             ('open', [refused]), (path, archive), ('model', state)]
elif sys.argv[2] == 'loaded':
    cases = [('launch', ['menu shortcuts: 20 live main-nib outlets preserve individual keys and masks PASS', exit0])] * 2
commands = ['darwinrun probe ' + arg for arg, _ in cases]
expected = [line for cmd, (_, result) in zip(commands, cases) for line in ['space> ' + cmd, *result]]
expected += ['space> halt', '  halting on request']
qemu = subprocess.Popen(['qemu-system-x86_64', '-cpu', 'Nehalem', '-kernel', str(out/'guest.bin'),
                         '-m', '512M', '-no-reboot', '-display', 'none', '-monitor', 'none', '-serial', 'stdio'],
                        stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
data = bytearray(); sent = False; deadline = time.monotonic() + 45
try:
    while not data.endswith(b'halting on request\n') and time.monotonic() < deadline:
        if not select.select([qemu.stdout], [], [], 0.5)[0]: continue
        chunk = os.read(qemu.stdout.fileno(), 16384)
        if not chunk: break
        data.extend(chunk.replace(b'\r', b''))
        if not sent and b'space> ' in data:
            qemu.stdin.write(('\n'.join(commands + ['halt', ''])).encode()); qemu.stdin.flush(); sent = True
finally:
    qemu.terminate(); qemu.wait(timeout=10)
    (out/'menu-serial.log').write_bytes(data)
text = data.decode(errors='replace'); start = text.find('space> darwinrun')
actual = text[start:].splitlines()
print('\n'.join(actual))
if actual != expected: sys.exit('unexpected serial transcript; see menu-serial.log')
PY
done
