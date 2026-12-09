"""Pack inclusive ranges by Unicode plane; share repeated endpoint deltas."""
from itertools import accumulate, chain
from pathlib import Path
import re
import sys

planes = [[] for _ in range(17)]
last = -1
for line in Path(sys.argv[1]).read_text().splitlines():
    row = re.fullmatch(r'\{(0x[0-9a-f]+), (0x[0-9a-f]+)\},', line)
    if not row:
        raise ValueError(line)
    lo, hi = (int(value, 16) for value in row.groups())
    if not last < lo <= hi <= 0x10ffff:
        raise ValueError(line)
    last = hi
    while lo <= hi:
        end = min(hi, lo | 0xffff)
        planes[lo >> 16].append((lo & 0xffff, end & 0xffff))
        lo = end + 1

ranges = list(chain.from_iterable(planes))
widths = sorted({hi - lo for lo, hi in ranges})
if len(widths) > 256 or len(ranges) > 65535:
    raise ValueError('range table exceeds index widths')

def emit(ctype, name, values):
    print(f'static const {ctype} alphanumeric_{name}[] = {{' + ','.join(map(str, values)) + '};')

emit('uint16_t', 'plane', accumulate(map(len, planes), initial=0))
emit('uint16_t', 'start', (lo for lo, hi in ranges))
emit('uint16_t', 'width', widths)
emit('uint8_t', 'width_index', (widths.index(hi - lo) for lo, hi in ranges))
