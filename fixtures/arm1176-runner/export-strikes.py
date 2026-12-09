"""Export Space's licensed immutable bitmap strikes; never import guest font files."""
import re
import sys
from pathlib import Path


def glyphs(source, family):
    body = re.search(r'var fb-'+family+r'-strike: \[Int\] = \[([^\]]+)\]', source)[1]
    values = [int(word.strip(), 0) for word in re.sub(r'//[^\n]*', '', body).split(',')]
    stride = 3 if family == 'sans' else 2
    assert len(values) == stride * 95
    for start in range(0, len(values), stride):
        advance, lo, hi = ([8] if stride == 2 else []) + values[start:start+stride]
        assert 1 <= advance <= 8
        yield (advance, lo.to_bytes(4, 'little') + hi.to_bytes(4, 'little'))


if __name__ == '__main__':
    source = Path(sys.argv[1]).read_text()
    for family in ('sans', 'mono'):
        print('{')
        for advance, rows in glyphs(source, family):
            print('{%d,{%s}},' % (advance, ','.join(map(str, rows))))
        print('},')
