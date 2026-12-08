import os, select, subprocess, sys, time
from pathlib import Path

out = Path(sys.argv[1]); data = bytearray()
vm = subprocess.Popen(['qemu-system-x86_64', '-cpu','Nehalem','-m','512M','-kernel',str(out/'guest.bin'),
                       '-no-reboot','-display','none','-monitor','none','-serial','stdio'],
                      stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
sent = False; deadline = time.monotonic() + 45
try:
    while time.monotonic() < deadline and not data.endswith(b'halting on request\n'):
        if select.select([vm.stdout], [], [], .25)[0]:
            part = os.read(vm.stdout.fileno(), 16384)
            if not part: break
            data.extend(part.replace(b'\r', b''))
        if not sent and b'space> ' in data:
            vm.stdin.write(b'darwinrun probe\ndarwinrun probe shared\nhalt\n'); vm.stdin.flush(); sent = True
finally:
    vm.terminate(); vm.wait(timeout=10); (out/'serial.log').write_bytes(data)
text = data.decode(errors='replace'); tail = text[text.find('space> darwinrun'):]; print(tail)
if tail.splitlines() != ['space> darwinrun probe',
        'SDK: cell action received its owning button; replacement, zeroing target, nil and owner teardown verified',
        'Original: Preferences cell and owning button resolved; no action published. Absent SDK-guest target:',
        'SpectacleAppDelegate', 'darwin: process exit 0', 'space> darwinrun probe shared',
        'attempt second owner', 'darwin: process exit 127', 'space> halt', '  halting on request']:
    sys.exit(f'unexpected transcript: {out}/serial.log')
