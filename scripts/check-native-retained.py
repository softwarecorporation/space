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

from sci_fixture import fixture_events

root = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--in', dest='compiler', required=True)
p.add_argument('--out', type=Path, required=True)
p.add_argument('--cpu', choices=['qemu64','max'], default='qemu64')
rust = p.add_mutually_exclusive_group()
rust.add_argument('--rust-zlib', action='store_true',
                  help='verify a Cargo zlib stream with guest miniz_oxide and adler2')
rust.add_argument('--rust-checksum', action='store_true',
                  help='link crc32fast into the test kernel and compute the reference in QEMU')
rust.add_argument('--rust-adler', dest='oracle', action='store_const', const='adler',
                  help='compare guest adler2 with a native Cargo oracle')
rust.add_argument('--rust-murmur', dest='oracle', action='store_const', const='murmur',
                  help='compare guest hash32 Murmur3 with a native Cargo oracle')
rust.add_argument('--rust-inflate', action='store_true',
                  help='check raw DEFLATE output and rejection of a reserved block type')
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
expected = []
if a.rust_zlib:
    package = root/'fixtures/runtime-failure/zlib'
    stream = subprocess.check_output([
        'cargo', 'run', '--quiet', '--locked', '--features', 'host',
        '--manifest-path', str(package/'Cargo.toml'), '--target-dir', str(out/'oracle')], timeout=180)
    if not 7 <= len(stream) <= 128:
        raise SystemExit(f'unexpected zlib stream size: {len(stream)}')
    (out/'src').mkdir()
    for name in ('inauguration.package', 'Cargo.toml', 'src/lib.rs', 'src/main.rs'):
        (out/name).write_bytes((package/name).read_bytes())
    source = 'import '+json.dumps(str(package/'reference.in'))+'\n'+source
    checksum = int.from_bytes(stream[-4:], 'big')
    expected.append('retained-contract: zlib stream ' + ' '.join(map(str, stream)))
    expected.append(f'retained-contract: zlib header, extra bytes and trailer refusals, adler32 {checksum}')
    stores = '\n'.join(f'  store8(zbuf + {i}, {byte})' for i, byte in enumerate(stream))
    check = f'''  let zbuf = alloc({len(stream)})
{stores}
  let reference = retained-zlib(port, zbuf, {len(stream)})
  serial-write-cstr(port,"retained-contract: zlib header, extra bytes and trailer refusals, adler32 ")
  serial-write-dec-wide(port,reference)
  serial-nl(port)
''' + check
if a.rust_checksum or a.oracle:
    package = root/'fixtures/runtime-failure'/('checksum' if a.rust_checksum else a.oracle)
    (out/'inauguration.package').write_bytes((package/'inauguration.package').read_bytes())
    source = 'import '+json.dumps(str(package/'reference.in'))+'\n'+source
if a.rust_inflate:
    package = root/'fixtures/runtime-failure/inflate'
    (out/'src').mkdir()
    for name in ('inauguration.package', 'Cargo.toml', 'src/lib.rs'):
        (out/name).write_bytes((package/name).read_bytes())
    source = 'import '+json.dumps(str(package/'reference.in'))+'\n'+source
    decoded = subprocess.check_output([
        'cargo', 'run', '--quiet', '--locked', '--manifest-path', str(package/'Cargo.toml'),
        '--target-dir', str(out/'oracle')], timeout=180)
    if decoded != b'Space!' * 6:
        raise SystemExit(f'unexpected miniz_oxide oracle output: {decoded!r}')
    expected.append(f'retained-contract: miniz_oxide corrupt rejected, exact bytes {len(decoded)}')
    check = '''  let size = retained-inflate()
  serial-write-cstr(port,"retained-contract: miniz_oxide corrupt rejected, exact bytes ")
  serial-write-dec-wide(port,size)
  serial-nl(port)
''' + check
if a.rust_checksum:
    expected.append('retained-contract: crc32fast 1734147188')
    check = '''  let reference = runtime-instance-checksum(alloc(24))
  serial-write-cstr(port,"retained-contract: crc32fast ")
  serial-write-dec-wide(port,reference)
  serial-nl(port)
  retained-contract-run(port,reference)'''
if a.oracle:
    inputs = ['reference.in', 'inauguration.package', 'src/main.rs', 'Cargo.toml', 'Cargo.lock']
    if a.oracle == 'murmur':
        crate, function = 'hash32', 'retained-murmur3'
        # The local bytes-u32 adapter resolves relative to the staged package.
        inputs.append('src/lib.rs')
        (out/'src').mkdir()
        for name in ('Cargo.toml', 'src/lib.rs'):
            (out/name).write_bytes((package/name).read_bytes())
    else:
        crate, function = 'adler2', 'retained-adler32'
    oracle = subprocess.check_output([
        'cargo', 'run', '--quiet', '--locked', '--manifest-path', str(package/'Cargo.toml'),
        '--target-dir', str(out/'oracle')], text=True, timeout=180)
    if not re.fullmatch(r'[0-9]+\n', oracle):
        raise SystemExit(f'invalid {crate} oracle output: {oracle!r}')
    expected.append(f'retained-contract: {crate} {int(oracle)}')
    check = f'''  let reference = {function}(alloc(24))
  serial-write-cstr(port,"retained-contract: {crate} ")
  serial-write-dec-wide(port,reference)
  serial-nl(port)
''' + check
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
counter = fixture_events(out/'counter.sci', 0x7b000040)
allocation = fixture_events(out/'allocation.sci', 0x7a000040,
    'malloc abort calloc realloc realloc calloc malloc malloc malloc malloc '
    'free free free free realloc realloc realloc realloc realloc malloc malloc '
    'free free free realloc realloc calloc abort calloc')
kernel=(out/'kernel.bin').read_bytes()
received=bytearray()
# Connect before launch. A busy host can take longer to start QEMU than to
# run the guest, and a filesystem socket also limits the output path length.
serial,guest=socket.socketpair()
pidfile = out/'qemu.pid'

def receive_until(pattern, seconds, event):
    start = len(received)
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        try:
            block = serial.recv(65536)
        except socket.timeout:
            if qemu.poll() is not None:
                break
            continue
        if not block:
            break
        received.extend(block)
        if b'nanokernel fault handler halting' in received or re.search(rb'PANIC:.*\n', received):
            raise SystemExit(f'guest fault before {event}; see {out / "serial.log"}')
        if re.search(pattern, received[start:]):
            return
    raise SystemExit(f'missing {event}; see {out / "serial.log"}')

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
        receive_until(rb'space interactive shell.*\n', 90, 'shell greeting')
        serial.sendall(b'halt\n')
        receive_until(rb'halting on request', 20, 'halt acknowledgment')
        lines = received.decode(errors='replace').replace('\r\n', '\n').split('\n')
        transcript = [line.strip() if line.startswith('  SCI:') else line for line in lines[:-1]
                      if 'retained-contract:' in line or 'space interactive shell' in line
                      or line.strip().startswith(('SCI: manifest', 'SCI: bound', 'SCI: DENIED', 'SCI: starting'))]
        recovery = 'retained-contract: cumulative quota recovered 4'
        reuse = 'retained-contract: allocator release reuse 1734147188'
        for cycle in range(1, 71):
            for role in ('first', 'second', 'peer'):
                expected.extend((*allocation, f'SCI: starting retained-reuse-{role}'))
            expected.extend((reuse, *counter, 'SCI: starting counter-left',
                             *counter, 'SCI: starting counter-right',
                             *allocation, 'SCI: starting retained-initial-failure',
                             *counter, 'SCI: starting counter-reused',
                             *allocation, 'SCI: starting retained-quota',
                             *allocation, 'SCI: starting retained-allocation',
                             recovery, f'retained-contract: cycle {cycle}'))
        expected.extend(('retained-contract: private globals generation stale denial varied close order and stable resources PASS',
                         "space interactive shell -- type 'help'"))
        for index, (want, got) in enumerate(zip_longest(expected, transcript), 1):
            if got != want:
                raise SystemExit(f'retained event {index}: expected {want!r}, got {got!r}; see {out / "serial.log"}')
        cycles = sum(line.startswith('retained-contract: cycle ') for line in transcript)
        derived = {'initial_activations':9*cycles,'resumed_activations':23*cycles,
                   'heap_reads_after_resume':8*cycles,'normal_allocator_releases':3*cycles,
                   'allocator_quota_reuses':2*cycles,'quota_aborts':3*cycles,
                   'initial_entry_aborts':cycles,'resumed_entry_aborts':2*cycles,
                   'oversize_aborts':2*cycles,'cumulative_quota_aborts':cycles}
        report={'status':'passed','cycles':cycles,'cumulative_quota_recoveries':transcript.count(recovery),
                'allocator_release_reuses':transcript.count(reuse),'halt_acknowledged':True,
                'derived_from_cycles':list(derived),**derived,
                'checksum_reference':'crc32fast in guest kernel' if a.rust_checksum else 'known CRC-32',
                'initial_abort_no_handle':True,'initial_abort_exact_cap_domain_bytes':True,'initial_abort_peer_survives':True,'next_valid_same_image_fresh':True,'resumed_allocator_context':True,'allocator_free_realloc_reuse':True,'normal_allocator_release_reuse':True,'concurrent_allocator_peers_isolated':True,'source_images_byte_identical':True,'same_image_private_globals':True,'stale_generation_denied':True,'resource_invariants':['free-frame count','heap high water','domain count','capability count','object arena','exports','clone ownership'],'compiler':a.compiler,'compiler_sha256':hashlib.sha256(Path(a.compiler).read_bytes()).hexdigest(),'kernel_sha256':hashlib.sha256(kernel).hexdigest(),'image_sha256':hashlib.sha256((out/'combined.bin').read_bytes()).hexdigest()}
        if a.rust_inflate:
            report['miniz_oxide'] = {
                'oracle': decoded.decode('ascii'), 'guest_bytes': int(transcript[0].split()[-1]),
                'corrupt_rejected': True,
                'source_sha256': {name: hashlib.sha256((package/name).read_bytes()).hexdigest()
                                  for name in ('reference.in', 'inauguration.package', 'src/lib.rs',
                                               'src/main.rs', 'Cargo.toml', 'Cargo.lock')},
            }
        if a.oracle:
            report[crate] = {
                'oracle': int(oracle), 'guest': int(transcript[0].split()[-1]),
                'source_sha256': {name: hashlib.sha256((package/name).read_bytes()).hexdigest() for name in inputs},
            }
        if a.rust_zlib:
            report['zlib'] = {
                'stream_hex': stream.hex(), 'oracle_adler32': checksum,
                'guest_adler32': int(transcript[1].split()[-1]),
                'bad_header_rejected': True, 'bad_trailer_rejected': True,
                'extra_bytes_rejected': True,
                'source_sha256': {name: hashlib.sha256((package/name).read_bytes()).hexdigest()
                                  for name in ('reference.in', 'inauguration.package', 'src/lib.rs',
                                               'src/main.rs', 'Cargo.toml', 'Cargo.lock')},
            }
        (out/'report.json').write_text(json.dumps(report,indent=2)+'\n')
        print(f'PASS: retained SCI ownership and independent instance globals; {out}')
    finally:
        (out/'serial.log').write_bytes(received)
        qemu.terminate()
        try:qemu.wait(timeout=3)
        except subprocess.TimeoutExpired:qemu.kill();qemu.wait()
        pidfile.unlink(missing_ok=True)
