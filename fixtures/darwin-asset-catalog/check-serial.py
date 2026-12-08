import os, pathlib, select, subprocess, sys, time

out = pathlib.Path(sys.argv[1])
cmd = 'darwinrun probe /Applications/AssetProbe.app/Contents/Resources/Assets.car'
expected = [f'space> {cmd}', '0ecbddee598341ae60a5d37d624346a4b55ac00c5e782fa01df7b3e7e58c1c9f',
            'asset probe: clipped 8x3 BGRA source-over and stride guards ok', 'darwin: process exit 0',
            'space> halt', '  halting on request']
vm = subprocess.Popen(['qemu-system-x86_64', '-cpu', 'Nehalem', '-m', '512M', '-kernel', str(out/'asset-guest.bin'),
                       '-no-reboot', '-display', 'none', '-monitor', 'none', '-serial', 'stdio'],
                      stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
data = bytearray(); sent = False; deadline = time.monotonic() + 60
try:
    while time.monotonic() < deadline and not data.endswith(b'halting on request\n'):
        if select.select([vm.stdout], [], [], .25)[0]:
            part = os.read(vm.stdout.fileno(), 16384)
            if not part: break
            data.extend(part.replace(b'\r', b''))
        if not sent and b'space> ' in data:
            vm.stdin.write((cmd+'\nhalt\n').encode()); vm.stdin.flush(); sent = True
finally:
    vm.terminate(); vm.wait(timeout=10); (out/'asset-serial.log').write_bytes(data)
text = data.decode(errors='replace'); print(text)
if text[text.find('space> darwinrun'):].splitlines() != expected: sys.exit('unexpected guest transcript')
