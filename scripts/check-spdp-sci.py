#!/usr/bin/env python3
"""Real SCI frames control geometry and pixels in a loader-granted shared page."""
from boot_fixture_layout import stage_fixture
import argparse
import copy
import hashlib
import importlib.util
import json
import os
import re
import struct
import sys
from pathlib import Path
import socket
import subprocess
import time

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--in', dest='compiler', required=True)
parser.add_argument('--build-dir', type=Path, default=Path('/tmp/space-spdp-sci'))
args = parser.parse_args()
root = Path(__file__).resolve().parent.parent
out = args.build_dir.resolve()
out.mkdir(parents=True, exist_ok=True)
inputs = [root/'fixtures/spdp-sci/client.in', root/'protocol/display.in']
def source_hashes():
    return {str(path.relative_to(root)): hashlib.sha256(path.read_bytes()).hexdigest() for path in inputs}
source_snapshot = source_hashes()
with (out/'kernel.bin.log').open('w') as log:
    kernel = Path(subprocess.check_output(['bash', root/'scripts/select-kernel.sh', out],
                  env={**os.environ, 'IN': args.compiler}, stderr=log, text=True, timeout=180).strip())
with (out/'client.sci.log').open('w') as log:
    subprocess.run([args.compiler, 'compile', '--path', str(inputs[0]), '--entry', 'client-entry',
                    '--target', 'native', '--target-triple', 'x86_64-unknown-none', '--emit', 'sci',
                    '--base', '0x48000000', '--out', str(out/'client.sci')],
                   stdout=log, stderr=subprocess.STDOUT, check=True, timeout=180)
if source_hashes() != source_snapshot:
    raise AssertionError('source/protocol changed during SCI compilation')
(out/'source-hashes.json').write_text(json.dumps(source_snapshot, indent=2)+'\n')
metadata_path = out/'client.component-metadata.json'
raw = (out/'client.sci').read_bytes()
metadata = json.loads(metadata_path.read_text())
packager = root/'scripts/pack-spdp-sci.py'
spec = importlib.util.spec_from_file_location('space_spdp_pack', packager)
module = importlib.util.module_from_spec(spec)
sys.dont_write_bytecode = True
spec.loader.exec_module(module)
if struct.unpack_from('<Q', raw, 8)[0] != 3:
    raise AssertionError('expected raw grants mask 3')
packed = module.translate(raw, metadata)
if struct.unpack_from('<Q', packed, 8)[0] != 20:
    raise AssertionError('expected packed grants mask 20')
# Invalid names/rights/count/identity cannot mutate a previously valid artifact.
sentinel = out/'refusal-output.sci'
sentinel.write_bytes(b'preserve-existing-artifact')
invalid = []
for mutation in ('unknown', 'duplicate', 'missing', 'rights', 'target', 'component'):
    bad = copy.deepcopy(metadata)
    if mutation == 'unknown': bad['capabilities_required'][0]['name'] = 'unknown'
    elif mutation == 'duplicate': bad['capabilities_required'].append(copy.deepcopy(bad['capabilities_required'][0]))
    elif mutation == 'missing': bad['capabilities_required'].pop()
    elif mutation == 'rights': bad['capabilities_required'][0]['args'] = ['arbitrary']
    elif mutation == 'target': bad['target'] = 'wrong-target'
    else: bad['component'] = 'wrong-component'
    invalid.append((mutation, raw, bad))
bad_mask = bytearray(raw)
struct.pack_into('<Q', bad_mask, 8, 20)
invalid.append(('ordinal-mask', bytes(bad_mask), metadata))
for name, bad_image, bad_metadata in invalid:
    (out/'invalid.sci').write_bytes(bad_image)
    (out/'invalid.json').write_text(json.dumps(bad_metadata))
    rejected = subprocess.run(['python3', str(packager), str(out/'invalid.sci'), str(out/'invalid.json'), str(sentinel)], capture_output=True, text=True)
    if not (rejected.returncode != 0 and 'packaging refused' in rejected.stderr):
        raise AssertionError('malformed client did not trigger packaging refusal')
    if sentinel.read_bytes() != b'preserve-existing-artifact':
        raise AssertionError('rejected packaging changed artifact', name)
subprocess.run(['python3', str(packager), str(out/'client.sci'), str(metadata_path), str(out/'client-space.sci')], check=True)
image = bytearray(kernel.read_bytes())
client = (out/'client-space.sci').read_bytes()
offset = 0x2f0000 - 0x100000
# This fixture exclusively uses the existing Linux-proof slot, below the 3MiB heap.
if not (len(image) <= offset and len(client) <= 0x10000):
    raise AssertionError('fixture overlaps kernel/reserved heap')
if 0x2f0000 + len(client) > 0x300000:
    raise AssertionError('client extends into heap')
image = bytearray(stage_fixture(image,client,0x2f0000))
(out/'combined.bin').write_bytes(image)
serial_path, monitor_path = out/'serial.sock', out/'monitor.sock'
for path in (serial_path, monitor_path):
    if path.exists(): path.unlink()

def connect(path):
    deadline = time.monotonic()+20
    while time.monotonic() < deadline:
        channel = socket.socket(socket.AF_UNIX)
        try:
            channel.connect(str(path)); channel.settimeout(.2); return channel
        except OSError:
            channel.close(); time.sleep(.05)
    raise AssertionError(f'no QEMU socket: {path}')

with (out/'qemu.log').open('w') as log:
    qemu = subprocess.Popen(['qemu-system-x86_64', '-kernel', str(out/'combined.bin'), '-m', '256M', '-no-reboot', '-vga', 'std', '-display', 'none', '-serial', f'unix:{serial_path},server=on,wait=on', '-monitor', f'unix:{monitor_path},server=on,wait=off'], stdout=log, stderr=subprocess.STDOUT)
    serial = monitor = None
    data = bytearray()
    try:
        serial, monitor = connect(serial_path), connect(monitor_path)
        def wait(marker, start=0):
            deadline = time.monotonic()+30
            while marker.encode() not in data[start:] and time.monotonic() < deadline:
                try:
                    chunk = serial.recv(65536)
                    if not chunk: raise AssertionError('serial closed')
                    data.extend(chunk)
                except socket.timeout: pass
            (out/'serial.log').write_bytes(data)
            if marker.encode() not in data[start:]:
                raise AssertionError('missing serial marker', data[-3000:])
        def command(text):
            start = len(data)
            serial.sendall(text + b'\n')
            wait('space> ', start)
            return bytes(data[start:])

        wait('space> ')
        caps = int(re.search(rb'caps (0x[0-9a-f]+)', command(b'status'))[1], 16)
        for _ in range(63 - caps):
            if b'cap OK' not in command(b'cap'):
                raise AssertionError('capability check failed')
        for _ in range(63):
            if b'total 0x000000000000003f' in command(b'domain'):
                break
        else:
            raise AssertionError('expected one free domain')
        for phase, word, x in [(0, 'left', 40), (1, 'right', 400)]:
            if f'dsp: SCI frame proof {phase} PASS'.encode() not in command(f'dsp sci {word}'.encode()):
                raise AssertionError('SCI frame proof failed')
            time.sleep(.5)
            path = out/f'{word}.ppm'
            monitor.sendall(f'screendump {path}\n'.encode())
            deadline = time.monotonic()+5
            while (not path.exists() or path.stat().st_size < 1920*1080*3+17) and time.monotonic() < deadline: time.sleep(.05)
            header = path.read_bytes().split(b'\n', 3)
            if header[:3] != [b'P6', b'1920 1080', b'255']:
                raise AssertionError('unexpected PPM header', header[:3])
            pixels = header[3]
            def pixel(px, py): return pixels[(py*1920+px)*3:(py*1920+px)*3+3]
            for py in range(80, 96):
                for px in range(x, x+64):
                    expected = bytes((255, 0, 0)) if px < x+20 else bytes((0, 255, 0))
                    if pixel(px, py) != expected:
                        raise AssertionError('unexpected frame pixel', (word, px, py))
            if not (pixel(x, 79) == bytes((0, 0, 128)) and pixel(x, 96) == bytes((0, 0, 128))):
                raise AssertionError('surface height mismatch')
            other = 400 if x == 40 else 40
            if pixel(other, 80) != bytes((0, 0, 128)):
                raise AssertionError('old geometry remained visible')
            if not (pixel(x-1, 80) == bytes((0, 0, 128)) and pixel(x+64, 80) == bytes((0, 0, 128))):
                raise AssertionError('surface width mismatch')
            print(f'PASS SCI {word}: {4 if phase == 0 else 3} complete frames and exact 64x16 SCI-client pixels (forged cap-info restored)')
        for attempt in range(2):
            if b'dsp: SCI teardown PASS' not in command(b'dsp sci destroy'):
                raise AssertionError('SCI teardown failed')
            time.sleep(.5)
            path = out/f'destroy-{attempt}.ppm'
            monitor.sendall(f'screendump {path}\n'.encode())
            deadline = time.monotonic()+5
            while (not path.exists() or path.stat().st_size < 1920*1080*3+17) and time.monotonic() < deadline: time.sleep(.05)
            header = path.read_bytes().split(b'\n', 3)
            if header[:3] != [b'P6', b'1920 1080', b'255']:
                raise AssertionError('unexpected teardown PPM header')
            pixels = header[3]
            for x in (40, 400):
                for py in range(80, 96):
                    for px in range(x, x+64):
                        offset = (py*1920+px)*3
                        if pixels[offset:offset+3] != bytes((0, 0, 128)):
                            raise AssertionError('destroyed client pixels remained visible')
            print(f'PASS SCI teardown {attempt}: blue after destroy, harmless repeated request')
        if data.count(b'SCI: loading spdp-proof') != 1:
            raise AssertionError('proof reloaded the SCI instance')
        if data.count(b'SCI: domain created') != 1:
            raise AssertionError('proof allocated another domain')
        if data.count(b'dsp: same SCI instance, allocation counters unchanged') != 3:
            raise AssertionError('resume identity/allocation proof missing')
        print('PASS one SCI instance: stable domain, ring/pixel pages and allocation counters across three reentries')
        # Check before snapshot too: its unrelated allocation used to mask
        # a false successful move on an already destroyed surface.
        refused = command(b'dsp sci right')
        if not (b'proof failed' in refused and b'PASS' not in refused):
            raise AssertionError('expected refusal without success marker', refused)
        graph = command(b'snapshot')
        counts = command(b'status')
        memory = command(b'mem')
        for cycle in range(8):
            refused = command(b'dsp sci right')
            if not (b'proof failed' in refused and b'PASS' not in refused):
                raise AssertionError('expected refusal without success marker', refused)
            for side in (b'left', b'left', b'right', b'destroy'):
                result = command(b'dsp sci ' + side)
                if not (b'same SCI instance' in result and b'PASS' in result):
                    raise AssertionError('SCI instance was not reused', (cycle, result))
            if not (command(b'snapshot') == graph and command(b'status') == counts):
                raise AssertionError('graph or status changed after teardown')
            if command(b'mem') != memory:
                raise AssertionError('heap changed after teardown')
        if data.count(b'SCI: loading spdp-proof') != 1:
            raise AssertionError('expected one SPDP proof load')
        print('PASS eight reopen cycles on the last slot, no post-destroy move or resource growth')
    finally:
        (out/'serial.log').write_bytes(data)
        if serial: serial.close()
        if monitor: monitor.close()
        qemu.terminate()
        try: qemu.wait(timeout=3)
        except subprocess.TimeoutExpired: qemu.kill(); qemu.wait()
