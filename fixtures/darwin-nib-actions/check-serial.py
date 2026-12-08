import os, select, subprocess, sys, time
from pathlib import Path

out, selector = Path(sys.argv[1]), sys.argv[2]
vm = subprocess.Popen(['qemu-system-x86_64', '-cpu','Nehalem','-m','512M','-kernel',str(out/'guest.bin'),
                       '-no-reboot','-display','none','-monitor','none','-serial','stdio'],
                      stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
data = bytearray(); sent = False
try:
    deadline = time.monotonic() + 45
    while time.monotonic() < deadline and not data.endswith(b'halting on request\n'):
        if select.select([vm.stdout], [], [], .25)[0]:
            part = os.read(vm.stdout.fileno(), 16384)
            if not part: break
            data.extend(part.replace(b'\r', b''))
        if not sent and b'space> ' in data:
            vm.stdin.write(b'darwinrun probe\ndarwinrun probe inline\nhalt\n'); vm.stdin.flush(); sent = True
finally:
    vm.terminate(); vm.wait(timeout=10); (out/'serial.log').write_bytes(data)
text = data.decode(errors='replace'); tail = text[text.find('space> darwinrun'):]; print(tail)
if tail.splitlines() != ['space> darwinrun probe',
        f'SDK: {selector}: received menu item and late-routed button; wrong ABI and malformed links left output untouched',
        'Release: 26 explicit controls plus one inline submenu; two terminate: routes resolve without sending',
        "SDK guest lacks release delegate; About, submenu and cell results match this guest's metadata",
        'darwin: process exit 0', 'space> darwinrun probe inline',
        'Inline control: SDK client method resolves item to submenu; nil or unrelated submenu refused',
        'darwin: process exit 0', 'space> halt', '  halting on request']:
    sys.exit(f'unexpected transcript: {out}/serial.log')
