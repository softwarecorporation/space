import os, select, subprocess, sys, time
from pathlib import Path

out = Path(sys.argv[1]); data = bytearray()
commands = ['darwinrun probe', 'darwinrun probe unsupported', 'halt']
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
            vm.stdin.write(('\n'.join(commands) + '\n').encode()); vm.stdin.flush(); sent = True
finally:
    vm.terminate(); vm.wait(timeout=10); (out/'serial.log').write_bytes(data)
text = data.decode(errors='replace'); actual = text[text.find('space> darwinrun'):].splitlines()
print('\n'.join(actual))
if actual != ['space> ' + commands[0], 'SDK: assign app; zeroing menu, replacement, opt-out and teardown verified',
              'Release: NSFontManager resolves; full plan and delegate pair lack application delegate in this SDK guest; conforming destination resolves both setters',
              'darwin: process exit 0', 'space> ' + commands[1], 'darwin: process exit 127', 'space> halt', '  halting on request']:
    sys.exit('unexpected delegate transcript')
