#!/usr/bin/env python3
"""Exercise retained SCI ownership, image globals, stale tokens and resource reuse."""
import argparse
import hashlib
from itertools import zip_longest
import json
import os
from pathlib import Path
import re
import socket
import subprocess
import time

root = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--in', dest='compiler', required=True)
p.add_argument('--out', type=Path, required=True)
p.add_argument('--cpu', choices=['qemu64','max'], default='qemu64')
p.add_argument('--rust-checksum', action='store_true',
               help='link crc32fast into the test kernel and compute the reference in QEMU')
a = p.parse_args()
startup = os.environ.get('QEMU_STARTUP_TIMEOUT', '300')
if not re.fullmatch('[1-9][0-9]{0,3}', startup):
    p.error('QEMU_STARTUP_TIMEOUT must be 1 to 9999 seconds')
out = a.out.resolve()
if out.exists() and any(out.iterdir()):
    p.error('--out must be new or empty')
out.mkdir(parents=True, exist_ok=True)
source = (root/'kernel/kernel-root.in').read_text()
source = re.sub(r'import "\.\./([^"]+)"', lambda m: 'import '+json.dumps(str(root/m.group(1))), source)
if source.count('  shell(port)') != 1:
    raise SystemExit('expected exactly one shell entry in kernel-root.in')
check = '  retained-contract-run(port,1734147188)'
if a.rust_checksum:
    package = root/'fixtures/runtime-failure/checksum'
    (out/'inauguration.package').write_bytes((package/'inauguration.package').read_bytes())
    source = 'import '+json.dumps(str(package/'reference.in'))+'\n'+source
    check = '''  let reference = runtime-instance-checksum(alloc(24))
  serial-write-cstr(port,"retained-contract: crc32fast ")
  serial-write-dec-wide(port,reference)
  serial-nl(port)
  retained-contract-run(port,reference)'''
source = source.replace('  shell(port)', check+'\n  shell(port)')
source = 'import '+json.dumps(str(root/'fixtures/runtime-failure/retained-contract.in'))+'\n'+source
(out/'kernel.in').write_text(source)
with (out/'compile.log').open('w') as log:
    for command in [
        ['nasm','-f','bin',str(root/'boot/multiboot.asm'),'-o',str(out/'trampoline.bin')],
        [a.compiler,'compile','--path',str(root/'fixtures/runtime-failure/global-state.in'),'--entry','fresh-entry','--target','native','--target-triple','x86_64-unknown-none','--emit','sci','--base','0x7b000000','--out',str(out/'counter.sci')],
        [a.compiler,'compile','--path',str(root/'fixtures/runtime-failure/retained-allocation.in'),'--entry','retained-entry','--target','native','--target-triple','x86_64-unknown-none','--emit','sci','--base','0x7a000000','--out',str(out/'allocation.sci')],
        [a.compiler,'compile','--path',str(out/'kernel.in'),'--entry','kernel-entry','--emit','boot','--trampoline',str(out/'trampoline.bin'),'--target','native','--target-triple','x86_64-unknown-none','--linkage','static-lib','--out',str(out/'kernel.bin')],
    ]:
        subprocess.run(command,stdout=log,stderr=subprocess.STDOUT,check=True,timeout=180)
    subprocess.run(['python3',str(root/'scripts/pack-sci-image.py'),str(out/'kernel.bin'),str(out/'combined.bin'),f'254:{out}/counter.sci',f'255:{out}/allocation.sci'],stdout=log,stderr=subprocess.STDOUT,check=True,timeout=60)
kernel=(out/'kernel.bin').read_bytes()
received=bytearray()
# Connect before launch. A busy host can take longer to start QEMU than to
# run the guest, and a filesystem socket also limits the output path length.
serial,guest=socket.socketpair()
pidfile = out/'qemu.pid'
with serial,guest,(out/'qemu.log').open('w') as qlog:
    qemu=subprocess.Popen(['qemu-system-x86_64','-kernel',str(out/'combined.bin'),'-m','512M','-cpu',a.cpu,'-display','none','-no-reboot',
                           '-pidfile',str(pidfile),'-chardev',f'socket,id=guest,fd={guest.fileno()}','-serial','chardev:guest'],
                          pass_fds=(guest.fileno(),),stdout=qlog,stderr=subprocess.STDOUT)
    try:
        guest.close()
        # QEMU creates this file only after the host has loaded the executable.
        deadline = time.monotonic() + int(startup)
        while not pidfile.exists():
            if qemu.poll() is not None or time.monotonic() >= deadline:
                raise SystemExit(f'QEMU did not start; see {out / "qemu.log"}')
            time.sleep(.1)
        serial.settimeout(.2)
        deadline=time.monotonic()+90
        while time.monotonic()<deadline:
            try:
                block=serial.recv(65536)
                if not block:break
                received.extend(block)
                if b'nanokernel fault handler halting' in received or re.search(rb'PANIC:.*\n', received):
                    raise SystemExit(f'guest fault; see {out / "serial.log"}')
                if re.search(rb'space interactive shell.*\n', received):
                    break
            except socket.timeout:
                if qemu.poll() is not None:break
        lines = received.decode(errors='replace').replace('\r\n', '\n').split('\n')
        transcript = [line for line in lines[:-1] if 'retained-contract:' in line or 'space interactive shell' in line]
        expected = ['retained-contract: crc32fast 1734147188'] if a.rust_checksum else []
        recovery = 'retained-contract: cumulative quota recovered 4'
        for cycle in range(1, 71):
            expected.extend((recovery, f'retained-contract: cycle {cycle}'))
        expected.extend(('retained-contract: private globals generation stale denial varied close order and stable resources PASS',
                         "space interactive shell -- type 'help'"))
        for index, (want, got) in enumerate(zip_longest(expected, transcript), 1):
            if got != want:
                raise SystemExit(f'retained event {index}: expected {want!r}, got {got!r}; see {out / "serial.log"}')
        serial.sendall(b'halt\n')
        cycles = sum(line.startswith('retained-contract: cycle ') for line in transcript)
        derived = {'initial_activations':6*cycles,'resumed_activations':13*cycles,
                   'heap_reads_after_resume':cycles,'quota_aborts':3*cycles,
                   'initial_entry_aborts':cycles,'resumed_entry_aborts':2*cycles,
                   'oversize_aborts':2*cycles,'cumulative_quota_aborts':cycles}
        report={'status':'passed','cycles':cycles,'cumulative_quota_recoveries':transcript.count(recovery),
                'derived_from_cycles':list(derived),**derived,
                'checksum_reference':'crc32fast in guest kernel' if a.rust_checksum else 'known CRC-32',
                'initial_abort_no_handle':True,'initial_abort_exact_cap_domain_bytes':True,'initial_abort_peer_survives':True,'next_valid_same_image_fresh':True,'resumed_allocator_context':True,'source_images_byte_identical':True,'same_image_private_globals':True,'stale_generation_denied':True,'resource_invariants':['free-frame count','heap high water','domain count','capability count','object arena','exports','clone ownership'],'compiler':a.compiler,'compiler_sha256':hashlib.sha256(Path(a.compiler).read_bytes()).hexdigest(),'kernel_sha256':hashlib.sha256(kernel).hexdigest(),'image_sha256':hashlib.sha256((out/'combined.bin').read_bytes()).hexdigest()}
        (out/'report.json').write_text(json.dumps(report,indent=2)+'\n')
        print(f'PASS: retained SCI ownership and independent instance globals; {out}')
    finally:
        (out/'serial.log').write_bytes(received)
        qemu.terminate()
        try:qemu.wait(timeout=3)
        except subprocess.TimeoutExpired:qemu.kill();qemu.wait()
        pidfile.unlink(missing_ok=True)
