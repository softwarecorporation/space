"""Validate and embed native View IR. Only the surface owner supplies bindings."""

import argparse
import json
from pathlib import Path
import re
import subprocess


ROOT = Path(__file__).resolve().parents[1]
OWNERS = {
    'display': ('space.display', (
        'shell/launcher/launcher-row', 'shell/launcher/launcher-empty',
        'shell/launcher/launcher-footer', 'shell/launcher/launcher-search',
    )),
    'desktop': ('space.app', (
        'apps/settings/appearance-preset', 'apps/files/files-open', 'apps/files/files-edit',
        'apps/files/files-range', 'gnome-result', 'alp-result',
        'apps/calendar/calendar-day', 'apps/calendar/calendar-label', 'apps/calendar/calendar-control',
        'apps/radix/base-converter', 'apps/tasks/task-row',
        'apps/editor/editor-tab', 'apps/editor/editor-status', 'shared/keycap',
        'reader-header', 'reader-status', 'reader-message',
    )),
}


def require(ok, error):
    if not ok:
        raise ValueError(error)


def keys(obj, allowed):
    require(isinstance(obj, dict), 'expected a View IR object')
    extra = obj.keys() - set(allowed.split())
    require(not extra, f'unsupported View IR fields: {sorted(extra)}')


def size(value, minimum=0):
    require(type(value) in (int, float) and minimum <= value <= 96 and int(value) == value,
            f'invalid pixel size {value!r}')


def style(node, attrs):
    s = node['style']
    keys(s, 'classes id ' + attrs)
    if 'id' in s:
        require(isinstance(s['id'], str) and s['id'] and s['id'].isprintable(), 'invalid style.id')
    for key in ('foregroundColor', 'backgroundColor'):
        if key in s:
            require(re.fullmatch(r'#[0-9A-Fa-f]{6}', s[key]), f'invalid {key}')
    for key in ('padding', 'paddingHorizontal', 'paddingVertical', 'cornerRadius'):
        if key in s:
            size(s[key])
    if 'fontSize' in attrs:
        size(s['fontSize'], 1)
        require('foregroundColor' in s, 'missing foregroundColor')
    return s


def validate(node, scope='', sized=False):
    kind = node['kind']
    if kind == 'text':
        keys(node, 'kind content bind style')
        require(node['content'] == '' and node['bind'] in (scope + 'title', scope + 'detail'), 'expected a bound text node')
        s = style(node, 'fontSize foregroundColor textAlign')
        require(s.get('textAlign', 'leading') in ('leading', 'center', 'trailing'), 'unsupported text alignment')
    elif kind == 'if':
        keys(node, 'kind condition thenChildren elseChildren')
        require(node['condition'] == scope + 'selected', 'unbound condition')
        for branch in ('thenChildren', 'elseChildren'):
            child, = node[branch]
            require(child['kind'] in ('stack', 'text'), 'expected a stack or text in each branch')
            validate(child, scope, sized)
    elif kind == 'stack':
        keys(node, 'kind axis alignItems justifyContent spacing style children')
        require(node['axis'] in ('row', 'column'), 'unsupported stack axis')
        require(node.get('alignItems', 'start') in ('start', 'center', 'end', 'stretch'), 'unsupported alignItems')
        require(node.get('justifyContent', 'start') in ('start', 'center', 'end', 'between'), 'unsupported justifyContent')
        size(node.get('spacing', 0))
        attrs = 'flexDirection padding paddingHorizontal paddingVertical backgroundColor cornerRadius'
        s = style(node, attrs + (' height' if sized else ''))
        if sized:
            size(s['height'], 1)
        require(s.get('flexDirection', node['axis']) == node['axis'], 'inconsistent flex direction')
        require(node['children'], 'empty text stack')
        ids = {s.get('id')}
        for child in node['children']:
            require(child['kind'] == 'text', 'expected a text child')
            validate(child, scope)
            if 'id' in child['style']:
                identity = child['style']['id']
                require(identity not in ids, 'duplicate style.id in active subtree')
                ids.add(identity)
    elif kind == 'input':
        keys(node, 'kind bind placeholder secure multiline style')
        require(node['bind'] == 'query', 'unbound input')
        require(node['secure'] is False and node['multiline'] is False, 'expected plain single-line input')
        hint = node['placeholder']
        require(isinstance(hint, str) and 0 < len(hint.encode()) <= 96 and hint.isprintable(),
                'expected a printable placeholder of 1 to 96 UTF-8 bytes')
        s = style(node, 'inputType fontSize foregroundColor backgroundColor padding cornerRadius')
        require(s.get('inputType', 'text') in ('search', 'text'), 'unsupported input type')
    elif kind == 'button':
        keys(node, 'kind label labelParts onClick style')
        require(node['label'] == '' and node['labelParts'] == [{'kind': 'expr', 'value': 'label'}],
                'expected a bound label')
        s = style(node, 'fontSize foregroundColor backgroundColor cornerRadius textAlign padding')
        require(s.get('padding') == 0, 'Files buttons require p-0 to fit the 26px toolbar')
        require(s['textAlign'] == 'center', 'expected centered button text')
    else:
        raise ValueError(f'unsupported node {kind!r}')


def validate_list(node):
    keys(node, 'kind axis spacing style children')
    require(node['kind'] == 'stack' and node['axis'] == 'column', 'expected a list column')
    size(node.get('spacing', 0))
    style(node, 'flexDirection paddingHorizontal paddingVertical')
    loop, footer = node['children']
    keys(loop, 'kind bind itemName itemBody')
    require((loop['kind'], loop['bind'], loop['itemName']) == ('forEach', 'rows', 'row'), 'unbound list')
    item, = loop['itemBody']
    require(item['kind'] == 'if' and footer['kind'] == 'stack', 'expected selectable rows and footer')
    validate(item, 'row.', sized=True)
    validate(footer, sized=True)
    on, off = item['thenChildren'][0], item['elseChildren'][0]
    require(on['kind'] == off['kind'] == 'stack' and on['style']['height'] == off['style']['height'],
            'selection cannot move list hit targets')


def embed(path, package):
    ir = json.loads(subprocess.check_output(['crepus', 'native', 'ir', path]))
    keys(ir, 'version root')
    require(type(ir['version']) is int and ir['version'] == 7, f"unsupported View IR version {ir['version']}")
    node, = ir['root']
    if path.stem == 'base-converter':
        validate_list(node)
    else:
        validate(node)
    action = {'files-open': 'open', 'files-edit': 'edit'}.get(path.stem)
    require((node['kind'] == 'button') == (action is not None) and node.get('onClick') == action,
            'control does not match host bindings')
    require((node['kind'] == 'input') == (path.stem == 'launcher-search'), 'input does not match host bindings')
    data = json.dumps(ir, separators=(',', ':'), ensure_ascii=False)
    require('\\' not in data and len(data.encode()) <= 8192, 'expected compact IR without escaped strings, at most 8192 bytes')
    return (f'package {package}\n\n// Native View IR from {path.relative_to(ROOT)} via scripts/crepus_view.py.\n'
            f'const VIEW-{path.stem.upper()} = {json.dumps(data, ensure_ascii=False)}\n').encode()


def slots(node):
    children = [child for key in ('thenChildren', 'elseChildren', 'itemBody', 'children')
                for child in node.get(key, [])]
    return max([1 + len(node.get('children', [])), *(slots(child) for child in children)])


def storage(stride=4):
    # Boot globals require integer literals. Derive the layout from its final
    # offsets and the private mapping, including 128 binding bytes per leaf.
    driver = (ROOT / 'components/crepus-view.in').read_text()
    protocol = (ROOT / 'protocol/window.in').read_text()

    def constant(source, name):
        return int(re.search(rf'^const {name} = (\d+)$', source, re.M)[1])

    capacity = constant(protocol, 'WINDOW-VIEW-BYTES')
    element = constant(driver, 'VIEW-SNAPSHOT') + 128
    record = constant(driver, 'VIEW-HEADER') + stride * element
    scenes = (capacity - constant(driver, 'VIEW-PREFIX')) // record
    require(scenes > 0, 'view exceeds private scene storage')
    return ('package space.ui\n\n// Private scene layout from scripts/crepus_view.py.\n'
            f'const VIEW-STRIDE = {stride}\nconst VIEW-ELEMENT = {element}\n'
            f'const VIEW-RECORD = {record}\nconst VIEW-BYTES = {capacity}\nconst VIEW-SCENES = {scenes}\n').encode()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('templates', type=Path, nargs='*')
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    requested = {p.resolve() for p in args.templates}
    outputs = {}
    stride = 4
    for owner, (package, names) in OWNERS.items():
        for name in names:
            src = ROOT / 'ui' / f'{name}.crepus'
            dest = ROOT / 'components' / owner / f'{src.stem}.generated.in'
            if src not in requested and not src.exists() and not dest.exists():
                continue
            try:
                if args.templates and src not in requested:
                    if not dest.exists():
                        continue
                    packed = dest.read_bytes()
                else:
                    requested.discard(src)
                    packed = outputs[dest] = embed(src, package)
                ir = json.loads(json.loads(packed.split(b' = ', 1)[1]))
                stride = max(stride, slots(ir['root'][0]))
            except (OSError, subprocess.CalledProcessError, KeyError, TypeError, ValueError) as err:
                parser.error(f'{src}: {err}')
    if requested or not outputs:
        parser.error(f'no surface binding for {requested}')
    outputs[ROOT / 'components/crepus-storage.generated.in'] = storage(stride)
    for dest, data in outputs.items():
        if args.check:
            if not dest.is_file() or dest.read_bytes() != data:
                parser.error(f'{dest} is stale; run python3 scripts/crepus_view.py')
        else:
            dest.write_bytes(data)
        print(dest.relative_to(ROOT))


if __name__ == '__main__':
    main()
