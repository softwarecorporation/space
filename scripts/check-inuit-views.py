"""Render Space's embedded View IR with a separately built Inuit CLI."""

import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile

from PIL import Image

from crepus_view import OWNERS, ROOT
from inuit_payload import load_payload


def check(inuit, tmp, view, selected, title, w, h):
    name = view.name.split('.')[0]
    ir = tmp / 'view.json'
    ir.write_text(json.loads(view.read_bytes().split(b' = ', 1)[1]))
    context = tmp / f'context-{int(selected)}.json'
    bindings = dict(selected=selected, title=title, detail='42',
                    rows=[dict(title='Decimal', detail='10', selected=selected)])
    if name == 'files-open':
        bindings = {'label': 'Read' if selected else 'Open'}
    elif name == 'files-edit':
        bindings = {'label': 'Edit'}
    elif name == 'launcher-search':
        bindings = {'query': 'Clock' if selected else title}
    elif name == 'task-row':
        bindings.update(title='Buy milk', detail='Done' if selected else 'Open')
    context.write_text(json.dumps(bindings))
    tree, snap = tmp / 'tree.json', tmp / 'frame.png'
    subprocess.run([inuit, 'render', ir, '--context', context, '--width', str(w), '--height', str(h),
                    '--scale', '1', '--font', ROOT / 'assets/fonts/SpaceGeist.ttf',
                    '--tree', tree, '--snap', snap], check=True)
    result = json.loads(tree.read_text())
    if result['warnings']:
        raise AssertionError('unexpected rendering warnings', (name, result['warnings']))
    nodes = result['elements']
    text = [n['text'] for n in nodes if n['text']]
    if name in ('files-open', 'files-edit'):
        action = name.removeprefix('files-')
        if not (text == [bindings['label']] and any(n['event'] == action for n in nodes)):
            raise AssertionError('incorrect label or action', nodes)
        label, = (n for n in nodes if n['kind'] == 'text')
        x, y, width, height = label['rect']
        if not (0 <= x < x + width <= w and 0 <= y < y + height <= h):
            raise AssertionError('label outside view', label)
    elif name == 'launcher-search':
        expected = bindings['query'] or 'Search windows and commands…'
        if not any(n['kind'] == 'input' and n['text'] == expected for n in nodes):
            raise AssertionError('missing input text', nodes)
    elif name == 'task-row':
        if text != ['Buy milk', 'Done' if selected else 'Open']:
            raise AssertionError('unexpected task labels', text)
    else:
        if title not in text:
            raise AssertionError('missing title', (name, text))
    if name == 'base-converter':
        if not ('Decimal' in text and '10' in text):
            raise AssertionError('missing decimal value', text)
    with Image.open(snap) as frame:
        if frame.size != (w, h):
            raise AssertionError('unexpected rendered view dimensions')
        if name == 'keycap':
            if frame.getpixel((5, 5))[:3] != ((228, 228, 231) if selected else (65, 65, 71)):
                raise AssertionError('unexpected selection background at (5, 5)')
        if name == 'task-row':
            if frame.getpixel((8, 8))[:3] != ((20, 20, 23) if selected else (46, 46, 48)):
                raise AssertionError('unexpected selection background at (8, 8)')
        pixels = frame.convert('RGBA')
        (tmp / f'frame-{int(selected)}.bgra').write_bytes(pixels.tobytes('raw', 'BGRA'))
        return pixels


def check_guest(tmp, entries, view, width, height, denial=None):
    defines = [f'-D{name}={offset}' for name, offset in entries.items()]
    # Control v1 exports a button (1) with its action or an input (2) without one.
    control = {'files-open': b'\x01open', 'files-edit': b'\x01edit',
               'launcher-search': b'\x02'}.get(view.name.split('.')[0], b'')
    if control:
        defines.append('-DCONTROL')
    trace = []
    if denial:
        name, error, address = denial
        defines.append(f'-DDENY_{name}')
        trace = ['-d', 'int', '-D', name]
    subprocess.run(['nasm', '-f', 'bin', *defines, f'-DW={width}', f'-DH={height}',
                    ROOT / 'scripts/inuit-guest.asm', '-o', 'guest.bin'], cwd=tmp, check=True)
    result = subprocess.run([
        'qemu-system-x86_64', '-m', '32M', '-kernel', 'guest.bin', '-display', 'none',
        '-no-reboot', '-nic', 'none', '-debugcon', 'stdio', '-device', 'isa-debug-exit,iobase=0xf4,iosize=4',
        *trace,
    ], cwd=tmp, stdout=subprocess.PIPE, timeout=120)
    if denial:
        fault = next((line for line in (tmp / name).read_text().splitlines() if 'v=0e' in line), '')
        if result.stdout or f'e={error:04x} i=0 cpl=3' not in fault or f'CR2={address:016x}' not in fault:
            raise RuntimeError(f'{name}: unexpected guest fault: {fault!r}')
        return
    if result.returncode != 1 or result.stdout != (b'DPRU' + control) * 2 + b'A!':
        raise RuntimeError(f'{view.name}: guest exit {result.returncode}, completed stages {result.stdout!r}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('inuit', help='path to the Inuit executable')
    parser.add_argument('--payload', type=Path, help='also compare a freestanding Inuit manifest in QEMU')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as directory:
        tmp = Path(directory)
        if args.payload:
            image, entries = load_payload(args.payload)
            print('Relocated Inuit SHA-256:', hashlib.sha256(image).hexdigest())
            (tmp / 'payload.bin').write_bytes(image)
            (tmp / 'font.ttf').write_bytes((ROOT / 'assets/fonts/SpaceGeist.ttf').read_bytes())
        for owner, (_, names) in OWNERS.items():
            views = sorted((ROOT / 'components' / owner).glob('*.generated.in'))
            expected = {f'{Path(name).name}.generated.in' for name in names
                        if (ROOT / 'ui' / f'{name}.crepus').is_file()}
            mismatch = expected.symmetric_difference(view.name for view in views)
            if mismatch or not views:
                parser.error(f'{owner}: check generated views with scripts/crepus_view.py --check: {sorted(mismatch)}')
            for view in views:
                cases = [('Esc', 360, 128)]
                if view.name == 'keycap.generated.in':
                    cases = [('Esc', 64, 24), ('Enter', 44, 20)]
                elif view.name == 'files-open.generated.in':
                    cases = [('Open', 48, 26), ('Read', 38, 26)]
                elif view.name == 'files-edit.generated.in':
                    cases = [('Edit', 48, 26)]
                elif view.name == 'launcher-search.generated.in':
                    cases = [('', 643, 16), ('Cloc', 643, 16), ('Cloc', 34, 16), ('Cloc', 35, 16)]
                references = {}
                for title, width, height in cases:
                    frames = [check(args.inuit, tmp, view, selected, title, width, height)
                              for selected in (False, True)]
                    if title in references:
                        # A clipped suffix can leave both frames identical. Compare each to its wide crop.
                        for frame, wide in zip(frames, references[title]):
                            if frame != wide.crop((0, 0, width, height)):
                                raise AssertionError('narrow view differs from crop', (view.name, title, width))
                    elif view.name in ('launcher-search.generated.in', 'files-open.generated.in'):
                        if frames[0] == frames[1]:
                            raise AssertionError('binding did not change pixels', (view.name, 'binding changed without visible text change'))
                        references[title] = frames
                    if args.payload:
                        check_guest(tmp, entries, view, width, height)
            backend = 'CLI + QEMU' if args.payload else 'CLI'
            print(f'PASS: {len(views)} {owner} views in both binding states ({backend})')
        if args.payload:
            # The mappings are common to all templates. Reuse the last image's inputs.
            for denial in [('SUPERVISOR', 5, 0x100000), ('CODE_WRITE', 7, 0x200000),
                           ('SCRATCH_EXEC', 21, 0x500000), ('GUARD', 4, 0xffffff)]:
                check_guest(tmp, entries, view, width, height, denial)
            print('PASS: CPL3 supervisor read, code write, scratch execution and stack guard denied')
