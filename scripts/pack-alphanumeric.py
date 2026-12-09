"""Index every 16th range; encode widths and intervening gaps as unsigned LEB128."""
from pathlib import Path
import re
import sys

starts, offsets, data = [], [], bytearray()

def append_delta(value):
    while value >= 128:
        data.append(128 | (value & 127))
        value >>= 7
    data.append(value)

last = -1
for i, line in enumerate(Path(sys.argv[1]).read_text().splitlines()):
    row = re.fullmatch(r'\{(0x[0-9a-f]+), (0x[0-9a-f]+)\},', line)
    if not row:
        raise ValueError(line)
    lo, hi = (int(value, 16) for value in row.groups())
    if not last < lo <= hi <= 0x10ffff:
        raise ValueError(line)
    if i % 16 == 0:
        starts.append(lo)
        offsets.append(len(data))
    else:
        append_delta(lo - last - 1)
    append_delta(hi - lo)
    last = hi
offsets.append(len(data))
if len(data) > 65535 or not starts:
    raise ValueError('expected a nonempty range table with 16-bit offsets')

def emit(ctype, name, values):
    print(f'static const {ctype} alphanumeric_{name}[] = {{' + ','.join(map(str, values)) + '};')

emit('uint32_t', 'start', starts)
emit('uint16_t', 'offset', offsets)
emit('uint8_t', 'delta', data)
