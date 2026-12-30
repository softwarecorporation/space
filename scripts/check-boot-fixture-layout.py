#!/usr/bin/env python3
"""Verify staging keeps all bytes and rejects overlap at the real boundaries."""
import argparse
import hashlib
import json
from pathlib import Path

from boot_fixture_layout import IMAGE_BASE, HEAP_BASE, stage_fixture

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--out',type=Path,required=True)
a=p.parse_args()
if a.out.exists() and any(a.out.iterdir()):p.error('--out must be new or empty')
a.out.mkdir(parents=True,exist_ok=True)
checks=[]
for physical in (0x2b0000,0x2c0000,0x2d0000,0x2e0000,0x2f0000):
    kernel=b'kernel'+bytes(physical-IMAGE_BASE-7)
    payload=b'fixture'+bytes(HEAP_BASE-physical-7)
    packed=stage_fixture(kernel,payload,physical)
    if packed[:len(kernel)] != kernel:
        raise AssertionError(f'kernel changed at fixture slot {physical:#x}')
    if packed[len(kernel):physical-IMAGE_BASE] != b'\0':
        raise AssertionError(f'incorrect padding before {physical:#x}')
    if packed[physical-IMAGE_BASE:] != payload or IMAGE_BASE+len(packed) != HEAP_BASE:
        raise AssertionError(f'fixture at {physical:#x} does not fill the slot intact')
    checks.append({'physical':hex(physical),'status':'passed','packed_sha256':hashlib.sha256(packed).hexdigest()})
for kernel,payload,physical in [
    (b'x'*(0x1f0000+1),b'x',0x2f0000),
    (b'x',b'x'*65537,0x2f0000),
    (b'x',b'',0x2f0000),
    (b'x',b'x',IMAGE_BASE-4096),
    (b'x',b'x',HEAP_BASE),
    (b'x',b'x',0x2f0001)]:
    try:stage_fixture(kernel,payload,physical)
    except ValueError:checks.append({'physical':hex(physical),'status':'refused-as-required'})
    else:raise AssertionError('unsafe fixture placement accepted')
# Realistic growth: the old slot must still fail; relocating the payload is
# different from dropping the kernel-size guard or moving the native heap.
kernel=bytes(0x180001);payload=b'fixture'
try:stage_fixture(kernel,payload,0x280000)
except ValueError:pass
else:raise AssertionError('old overlapping slot accepted')
packed=stage_fixture(kernel,payload,0x2f0000)
if packed[0x1f0000:] != payload:
    raise AssertionError('relocated fixture changed')
if HEAP_BASE != 0x300000:
    raise AssertionError(f'heap moved to {HEAP_BASE:#x}')
checks.append({'old_slot':'refused','new_slot':'passed','heap_unchanged':True})
# The standard kernel now overlaps the old duplicate input image. Retained
# launches use the same source for the paired proof and single-service recovery.
kernel=bytes(0x1d11f8)
seat=b's'*0xf000
try:stage_fixture(kernel,seat,0x2d1000)
except ValueError:pass
else:raise AssertionError('input fixture overlaps the standard kernel')
packed=stage_fixture(kernel,b'client',0x2e0000)
packed=stage_fixture(packed,seat,0x2f0000)
if packed[:len(kernel)] != kernel or packed[0x1e0000:0x1e0006] != b'client':
    raise AssertionError('staging the seat changed the kernel or client')
if packed[0x1f0000:] != seat or IMAGE_BASE+len(packed) >= HEAP_BASE:
    raise AssertionError('seat changed or reached the heap')
checks.append({'input_pair':'passed','old_input_slot':'refused'})
(a.out/'report.json').write_text(json.dumps({'status':'passed','checks':checks},indent=2)+'\n')
print(f'PASS: {len(checks)} boot fixture layout checks; heap remains at {HEAP_BASE:#x}')
