"""Pass the actual names from the first launch to a different launch in the same VM."""
from pathlib import Path
import os
import re
import select
import subprocess
import sys
import time

out = Path(sys.argv[1])
vm = subprocess.Popen(['qemu-system-x86_64', '-cpu', 'Nehalem', '-m', '512M', '-kernel', out/'guest.bin',
                       '-no-reboot', '-display', 'none', '-monitor', 'none', '-serial', 'stdio'],
                      stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)


def until(marker, log):
    data = bytearray()
    deadline = time.monotonic() + 30
    while not data.endswith(marker):
        if not select.select([vm.stdout], [], [], max(0, deadline - time.monotonic()))[0]:
            raise TimeoutError(bytes(data[-512:]))
        chunk = os.read(vm.stdout.fileno(), 8192)
        if not chunk:
            raise EOFError(bytes(data[-512:]))
        data.extend(chunk)
        log.write(chunk)
    return bytes(data)


try:
    with (out/'serial.log').open('wb') as log:
        until(b'space> ', log)
        args = b''
        for launch in range(2):
            command = b'darwinrun ports' + args
            vm.stdin.write(command + b'\n'); vm.stdin.flush()
            reply = until(b'space> ', log)
            expected = re.escape(command) + b'\n'
            if launch:
                expected += b"previous launch's task, host, reply and thread denied\n"
            match = re.fullmatch(expected + rb'rights ([0-9a-f]{8}(?: [0-9a-f]{8}){3})\ndarwin: process exit 0\nspace> ', reply)
            if not match:
                raise AssertionError(reply)
            args = b' ' + match[1]
        vm.stdin.write(b'halt\n'); vm.stdin.flush()
        until(b'halting on request\n', log)
finally:
    vm.terminate(); vm.wait(timeout=5)
print('PASS: SDK-compiled Mach client; live rights consumed, released and denied across two launches')
