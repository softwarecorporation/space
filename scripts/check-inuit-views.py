"""Render Space's embedded View IR with a separately built Inuit CLI."""

import argparse
import json
from pathlib import Path
import subprocess
import tempfile

from PIL import Image

from crepus_view import OWNERS, ROOT


def check(inuit, tmp, view, selected):
    name = view.name.split('.')[0]
    ir = tmp / 'view.json'
    ir.write_text(json.loads(view.read_bytes().split(b' = ', 1)[1]))
    context = tmp / 'context.json'
    context.write_text(json.dumps(dict(
        selected=selected, title='Esc', detail='42', label='Edit' if name == 'files-edit' else 'Open',
        query='Clock' if selected else '', rows=[dict(title='Decimal', detail='10', selected=selected)],
    )))
    tree, snap = tmp / 'tree.json', tmp / 'frame.png'
    w, h = (64, 24) if name == 'keycap' else (360, 128)
    subprocess.run([inuit, 'render', ir, '--context', context, '--width', str(w), '--height', str(h),
                    '--scale', '1', '--font', ROOT / 'assets/fonts/SpaceGeist.ttf',
                    '--tree', tree, '--snap', snap], check=True)
    result = json.loads(tree.read_text())
    assert not result['warnings'], (name, result['warnings'])
    nodes = result['elements']
    text = [n['text'] for n in nodes if n['text']]
    if name in ('files-open', 'files-edit'):
        action = name.removeprefix('files-')
        assert action.capitalize() in text and any(n['event'] == action for n in nodes), nodes
    elif name == 'launcher-search':
        assert any(n['kind'] == 'input' and n['text'] == ('Clock' if selected else 'Search windows and commands…') for n in nodes), nodes
    else:
        assert 'Esc' in text, (name, text)
    if name == 'base-converter':
        assert 'Decimal' in text and '10' in text, text
    if name == 'keycap':
        with Image.open(snap) as frame:
            assert frame.size == (w, h)
            assert frame.getpixel((5, 5))[:3] == ((228, 228, 231) if selected else (65, 65, 71))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('inuit', help='path to the Inuit executable')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as directory:
        for owner in OWNERS:
            views = sorted((ROOT / 'components' / owner).glob('*.generated.in'))
            assert views, owner
            for view in views:
                for selected in (False, True):
                    check(args.inuit, Path(directory), view, selected)
            print(f'PASS: {len(views)} {owner} views in both binding states')
