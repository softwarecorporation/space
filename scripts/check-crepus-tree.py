#!/usr/bin/env python3
"""Drive the presented AppDesktop tree with QEMU input, never a guest action RPC.

After build-images.sh, run bash scripts/check-crepus-tree.sh with the same IN
and BUILD_DIR. Each line of tree/{orbit,alpenglowed}.jsonl is one sampled
presentation. Within that boot, join children to roots by (owner, parent).
Re-resolve (owner, identity) before acting: a generation change invalidates
the old bounds. Zero-sized text has no paint. A selected tab has focus only
when its editor owns keyboard input. The trace omits bindings; the separate
PNG captures show the disposable guest's actual screen, including test text.
"""
from dataclasses import asdict, dataclass
from pathlib import Path
import json
import runpy
import socket
import subprocess
import sys
import time

shells = runpy.run_path(str(Path(__file__).with_name('check-desktop-shells.py')))


@dataclass(frozen=True)
class Node:
    role: str
    owner: int
    instance: int
    identity: int
    generation: int
    parent: int
    x: int
    y: int
    w: int
    h: int
    focused: int
    selected: int
    modified: int

    @property
    def key(self):
        return self.owner, self.identity


def snapshot(frame):
    assert not any(value in frame for value in ('README.md', 'notes.txt', 'private-draft'))
    nodes = {}
    for line in frame.splitlines():
        if not line.startswith('view '):
            continue
        _, role, *fields = line.split()
        assert role in ('tab', 'button', 'day', 'weekday', 'text'), line
        node = Node(role, *map(int, fields))
        assert node.owner > 0 and node.identity > 0 and node.generation > 0 and node.key not in nodes, line
        assert all(flag in (0, 1) for flag in (node.focused, node.selected, node.modified)), line
        if node.parent:
            root = nodes[node.owner, node.parent]
            assert role == 'text' and node.instance == root.instance, line
            if node.w:
                assert root.x <= node.x < node.x + node.w <= root.x + root.w, line
                assert root.y <= node.y < node.y + node.h <= root.y + root.h, line
        nodes[node.key] = node
    return nodes


def exercise(out, shell, serial, monitor):
    pending = ['']
    pointer = (960, 540)

    def read_until(marker):
        shells['wait_for'](serial, pending, marker, timeout=35)
        data, pending[0] = pending[0].split(marker, 1)
        return data

    def frame(action, marker):
        if isinstance(action, bytes):
            serial.sendall(action)
        else:
            shells['mon_cmd'](monitor, action)
        data = read_until(marker)
        assert 'CPL3 activation aborted' not in data, 'window activation failed'
        presented, _ = data.rsplit('view-presented', 1)
        tree = presented.rsplit('view-begin', 1)[1]
        nodes = snapshot(tree)
        with trace.open('a') as log:
            print(json.dumps([asdict(n) for n in nodes.values()]), file=log)
        return nodes

    def capture(name):
        return shells['capture'](monitor, out / 'frame.ppm', out / f'{shell}-{name}.png')

    def click(nodes, target, marker):
        nonlocal pointer
        assert nodes.get(target.key) == target, 'stale or missing control before motion'
        x, y = target.x + target.w // 2, target.y + target.h // 2
        assert target.role in ('tab', 'button') and 0 <= x < 1920 and 0 <= y < 1080
        while pointer != (x, y):
            dx = max(-400, min(400, x - pointer[0]))
            dy = max(-400, min(400, y - pointer[1]))
            nodes = frame(f'mouse_move {dx} {dy}', 'desktop-sci: frame done')
            pointer = pointer[0] + dx, pointer[1] + dy
        assert nodes.get(target.key) == target, 'stale or missing control before press'
        pressed = frame('mouse_button 1', marker)
        released = frame('mouse_button 0', 'desktop-sci: frame done')
        assert released == pressed, 'release changed the action'
        return released

    read_until('space> ')
    trace = out / f'{shell}.jsonl'
    trace.write_text('')
    frame(f'desktop {shell}\n'.encode(), 'desktop-sci: frame ready')
    search = b'\x0fREADME.md\r' if shell == 'orbit' else b'/README.md\r'
    frame(search, 'focus=Files')
    nodes = frame(b'\r', 'modified=0 bytes=89')
    first, second = sorted((n for n in nodes.values() if n.role == 'tab'), key=lambda n: n.instance)
    assert (first.instance, second.instance) == (0, 1)
    assert not first.selected and not first.focused and second.selected and second.focused
    for tab in first, second:
        assert len([n for n in nodes.values() if n.parent == tab.identity]) == 2
    before = capture('second')
    switched = click(nodes, first, 'modified=0 bytes=0')
    active = switched[first.key]
    assert active.selected and active.focused and active.generation > first.generation
    assert not switched[second.key].selected and not switched[second.key].focused
    draft = frame(b'private-draft', 'modified=1 bytes=13')
    assert not active.modified and draft[first.key].modified and not draft[second.key].modified
    assert draft[first.key].generation > active.generation
    after = capture('first')
    # Sample both strips away from the pointer and compare client content too.
    for tab in first, second:
        pt = tab.x + 4, tab.y + tab.h // 2
        assert (before.getpixel(pt) == (27, 27, 30)) == bool(tab.selected)
        assert (after.getpixel(pt) == (27, 27, 30)) == bool(draft[tab.key].selected)
    body = first.x, first.y + first.h + 10, 300, 75
    assert before.region(*body) != after.region(*body)
    restored = frame('sendkey ctrl-n', 'modified=0 bytes=89')
    assert restored[second.key].selected and restored[second.key].focused
    assert restored[first.key].modified and not restored[first.key].focused
    assert capture('restored').region(*body) == before.region(*body)
    if shell == 'orbit':
        calendar = frame(b'\x0c', 'cal=1')
        assert not any(n.focused for n in calendar.values())
        old, = (n for n in calendar.values() if n.role == 'button')
        dismissed = frame(b'\x1b', 'cal=0')
        assert old.key not in dismissed and dismissed[second.key].focused
        calendar = frame(b'\x0c', 'cal=1')
        button, = (n for n in calendar.values() if n.role == 'button')
        assert old.key not in calendar and button.owner != old.owner
        today, = (n for n in calendar.values() if n.role == 'day' and n.selected)
        assert today.instance == 15
        opened = click(calendar, button, 'focus=Calendar')
        assert button.key not in opened and today.key not in opened
    print(f'PASS {shell}: tabs {first.key}, {second.key}, generation {first.generation} -> '
          f'{active.generation} -> {draft[first.key].generation}, focus, selection and client pixels')


def run(out, shell):
    paths = [out / 'serial.sock', out / 'monitor.sock']
    for path in paths:
        path.unlink(missing_ok=True)
    proc = subprocess.Popen(['qemu-system-x86_64', '-kernel', out / 'image.bin', '-m', '512M',
                             '-rtc', 'base=2023-12-15T12:00:00', '-vga', 'std', '-display', 'none',
                             '-no-reboot', '-serial', f'unix:{paths[0]},server=on,wait=on',
                             '-monitor', f'unix:{paths[1]},server=on,wait=off'])
    try:
        with socket.socket(socket.AF_UNIX) as serial, socket.socket(socket.AF_UNIX) as monitor:
            for sock, path in zip((serial, monitor), paths):
                deadline = time.monotonic() + 10
                while not path.exists() and proc.poll() is None and time.monotonic() < deadline:
                    time.sleep(.05)
                sock.connect(str(path))
            exercise(out, shell, serial, monitor)
    finally:
        proc.kill()
        proc.wait()
        for path in paths:
            path.unlink(missing_ok=True)


if __name__ == '__main__':
    for shell in ('orbit', 'alpenglowed'):
        run(Path(sys.argv[1]).resolve(), shell)
