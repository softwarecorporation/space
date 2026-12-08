import os, select, subprocess, sys, time
from pathlib import Path

out = Path(sys.argv[1]); data = bytearray()
rows = ['projected window 147, content 152: {{450,334},{780,360}}',
        'Spectacle would like to control your windows using accessibility features.',
        'Grant access to this application in System Preferences.', 'Open System Preferences',
        'Quit Spectacle', 'Security & Privacy',
        'button 182 via cell 185 -> 9 openSystemPreferences: (unbound); button 193 -> 2 terminate:']
cases = [('missing', [], 10), ('inspect', rows + ['released window, retained child detached'], 0),
         ('prefs', rows, 127), ('modal', rows, 127), ('quit', rows, 0), ('launch', [], 127), ('quit', rows, 0)]
commands = ['darwinrun dialog ' + mode for mode, _, _ in cases]
want = [x for cmd, (_, lines, status) in zip(commands, cases) for x in
        ['space> ' + cmd, *lines, 'darwin: process exit ' + str(status)]] + ['space> halt', '  halting on request']
vm = subprocess.Popen(['qemu-system-x86_64', '-cpu','Nehalem','-m','512M','-kernel',str(out/'guest.bin'),
                       '-no-reboot','-display','none','-monitor','none','-serial','stdio'],
                      stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
sent=False; deadline=time.monotonic()+60
try:
    while time.monotonic()<deadline and not data.endswith(b'halting on request\n'):
        if select.select([vm.stdout], [], [], .25)[0]:
            part=os.read(vm.stdout.fileno(), 16384)
            if not part: break
            data.extend(part.replace(b'\r',b''))
        if not sent and b'space> ' in data:
            vm.stdin.write(('\n'.join(commands+['halt',''])).encode()); vm.stdin.flush(); sent=True
finally:
    vm.terminate(); vm.wait(timeout=10); (out/'dialog-serial.log').write_bytes(data)
text=data.decode(errors='replace'); actual=text[text.find('space> darwinrun'):].splitlines()
print('\n'.join(actual))
if actual!=want: sys.exit('unexpected guest transcript')
