import os, re, select, subprocess, sys, time
from pathlib import Path

out, factory = Path(sys.argv[1]), sys.argv[2]
modes = ['factory', 'default', 'wrong', 'late', 'invalid', 'reenter']
commands = ['darwinrun probe ' + mode for mode in modes] + ['halt']
vm = subprocess.Popen(['qemu-system-x86_64', '-cpu','Nehalem','-m','512M','-kernel',str(out/'guest.bin'),
                       '-no-reboot','-display','none','-monitor','none','-serial','stdio'],
                      stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
data = bytearray(); sent = False
try:
    deadline = time.monotonic() + 60
    while time.monotonic() < deadline and not data.endswith(b'halting on request\n'):
        if select.select([vm.stdout], [], [], .25)[0]:
            part = os.read(vm.stdout.fileno(), 16384)
            if not part: break
            data.extend(part.replace(b'\r', b''))
        if not sent and b'space> ' in data:
            vm.stdin.write(('\n'.join(commands) + '\n').encode()); vm.stdin.flush(); sent = True
finally:
    vm.terminate(); vm.wait(timeout=10); (out/'serial.log').write_bytes(data)
text = data.decode(errors='replace'); tail = text[text.find('space> darwinrun'):]; print(tail)
graph = r'Release: 54 objects, 51 links; owner-parented manager resolved; no writes\. Missing class:\n[A-Za-z_][A-Za-z_0-9]*'
expected = []
for mode, command in zip(modes, commands):
    expected.append(re.escape('space> ' + command))
    if mode in ('factory', 'default'):
        expected.extend([factory if mode == 'factory' else 'NSFontManager', graph, 'darwin: process exit 0'])
    else:
        if mode == 'reenter': expected.append('request shared identity inside init')
        expected.append('darwin: process exit 127')
expected += ['space> halt', '  halting on request']
if not re.fullmatch('\n'.join(expected) + '\n', tail):
    sys.exit('unexpected font-manager transcript')
