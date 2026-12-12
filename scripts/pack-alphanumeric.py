"""Index every 128th range; pack base-8 continuation digits two per byte."""
from pathlib import Path
import re
import sys

starts, offsets, digits = [], [], bytearray()

def append_delta(value):
    while value >= 8:
        digits.append(8 | (value & 7))
        value >>= 3
    digits.append(value)

last = -1
for i, line in enumerate(Path(sys.argv[1]).read_text().splitlines()):
    row = re.fullmatch(r'\{(0x[0-9a-f]+), (0x[0-9a-f]+)\},', line)
    if not row:
        raise ValueError(line)
    lo, hi = (int(value, 16) for value in row.groups())
    if not last < lo <= hi <= 0x10ffff:
        raise ValueError(line)
    if i % 128 == 0:
        starts.append(lo)
        offsets.append(len(digits))
    else:
        append_delta(lo - last - 1)
    append_delta(hi - lo)
    last = hi
offsets.append(len(digits))
if len(digits) > 65535 or not starts:
    raise ValueError('expected a nonempty range table with 16-bit offsets')

def emit(ctype, name, values):
    print(f'static const {ctype} alphanumeric_{name}[] = {{' + ','.join(map(str, values)) + '};')

emit('uint32_t', 'start', starts)
emit('uint16_t', 'offset', offsets)
digits.append(0)
emit('uint8_t', 'delta', [a | (b << 4) for a, b in zip(digits[::2], digits[1::2])])
