import os, select, subprocess, sys, time
from pathlib import Path

out, key = Path(sys.argv[1]), sys.argv[2]
data = bytearray()
vm = subprocess.Popen(['qemu-system-x86_64', '-cpu', 'Nehalem', '-m', '512M', '-kernel', str(out/'guest.bin'),
                       '-no-reboot', '-display', 'none', '-monitor', 'none', '-serial', 'stdio'],
                      stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
sent = False
try:
    deadline = time.monotonic() + 45
    while time.monotonic() < deadline and not data.endswith(b'halting on request\n'):
        if select.select([vm.stdout], [], [], .25)[0]:
            part = os.read(vm.stdout.fileno(), 16384)
            if not part: break
            data.extend(part.replace(b'\r', b''))
        if not sent and b'space> ' in data:
            vm.stdin.write(b'darwinrun probe\nhalt\n'); vm.stdin.flush(); sent = True
finally:
    vm.terminate(); vm.wait(timeout=10); (out/'serial.log').write_bytes(data)
text = data.decode(errors='replace'); tail = text[text.find('space> darwinrun'):]; print(tail)
if tail.splitlines() != ['space> darwinrun probe',
        f'binding: inherited {key} and backup setters received distinct subclass instances',
        'binding: incompatible, untyped, absent and direct routes refused; staged output and objects unchanged',
        'binding: NSApplication delegate setter untyped, NSMenu setter absent; original plan refused at NSFontManager',
        'darwin: process exit 0', 'space> halt', '  halting on request']:
    sys.exit(f'unexpected transcript: {out}/serial.log')
