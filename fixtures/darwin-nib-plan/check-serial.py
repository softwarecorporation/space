import os, select, subprocess, sys, time
from pathlib import Path

out=Path(sys.argv[1]); data=bytearray()
vm=subprocess.Popen(['qemu-system-x86_64','-cpu','Nehalem','-m','512M','-kernel',str(out/'plan-guest.bin'),
                     '-no-reboot','-display','none','-monitor','none','-serial','stdio'],
                    stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
sent=False; deadline=time.monotonic()+45
try:
    while time.monotonic()<deadline and not data.endswith(b'halting on request\n'):
        if select.select([vm.stdout],[],[],.25)[0]:
            part=os.read(vm.stdout.fileno(),16384)
            if not part: break
            data.extend(part.replace(b'\r',b''))
        if not sent and b'space> ' in data:
            vm.stdin.write(b'darwinrun probe\nhalt\n'); vm.stdin.flush(); sent=True
finally:
    vm.terminate(); vm.wait(timeout=10); (out/'plan-serial.log').write_bytes(data)
text=data.decode(errors='replace'); print(text)
if text[text.find('space> darwinrun'):].splitlines()!=['space> darwinrun probe',
        'nib popups: custom class preserved; five private item actions target the cell; Any selected',
        'nib boxes: vertical and horizontal separator frames in subview order; shared title not projected',
        'nib search: contents and placeholder projected; wrong private target rejected before output',
        'nib preflight: original and remapped updater identities; 8 switches, 2 checked; custom gray accepted; wrong cell and state rejected before output',
        'darwin: process exit 0','space> halt','  halting on request']:
    sys.exit('unexpected guest transcript')
