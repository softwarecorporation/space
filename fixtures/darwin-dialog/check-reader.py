"""Change archive identities, contents and topology without changing the release file."""
import ctypes as c
from pathlib import Path
import plistlib
import sys


class Rect(c.Structure):
    _fields_ = [(k, c.c_int) for k in 'xywh']


class Control(c.Structure):
    _fields_ = [(k, c.c_uint) for k in ('uid','cell','kind','target')] + [
        ('frame', Rect), ('value', c.c_char*256), ('action', c.c_char*256)]


class Window(c.Structure):
    _fields_ = [(k, c.c_uint) for k in ('owner','delegate','window','content','count')] + [
        ('frame', Rect), ('bounds', Rect), ('title', c.c_char*256), ('controls', Control*32)]


read = c.CDLL(sys.argv[1]).darwin_nib_window
read.argtypes = [c.c_char_p, c.c_uint, c.c_char_p, c.POINTER(Window)]
raw = Path(sys.argv[2]).read_bytes(); UID = plistlib.UID


def decode(blob):
    w = Window()
    return w if read(blob,len(blob),b'accessiblityAccessDialogWindow',c.byref(w)) else None


orig = decode(raw)
assert orig and orig.window == 147 and orig.controls[3].uid == 193
for mode in ('renumber','orphan','duplicate','wrong-cell','wrong-parent','wrong-control','invalid-frame','wrong-image','duplicate-action','wrong-target'):
    a = plistlib.loads(raw); o = a['$objects']
    if mode == 'renumber':
        def remap(v):
            if isinstance(v, UID): return UID(positions[v.data])
            if isinstance(v, dict): return {k: remap(value) for k,value in v.items()}
            if isinstance(v, list): return list(map(remap,v))
            return v
        o[196]['NS.string'] = 'Finish Review'; o[194] = '{{401, 270}, {126, 27}}'
        # Remove both labels from the visual, ownership and editor tables.
        o[153]['NS.objects'] = [UID(193),UID(199),UID(182)]
        for keys,values in ((318,324),(325,326)):
            for u in (154,157,174,176):
                i=o[keys]['NS.objects'].index(UID(u))
                o[keys]['NS.objects'].pop(i); o[values]['NS.objects'].pop(i)
        live={0}
        def visit(v):
            if isinstance(v,UID) and v.data not in live:
                live.add(v.data); visit(o[v.data])
            elif isinstance(v,(list,dict)):
                for item in v.values() if isinstance(v,dict) else v: visit(item)
        visit(a['$top'])
        order=[0,*sorted(live-{0},reverse=True)]
        positions={old:new for new,old in enumerate(order)}
        a['$top'] = remap(a['$top']); a['$objects'] = [remap(o[i]) for i in order]
    elif mode == 'orphan': o[153]['NS.objects'] = [UID(193),UID(199),UID(182)]
    elif mode == 'duplicate': o[153]['NS.objects'].append(UID(193))
    elif mode == 'wrong-cell': o[193]['NSCell'] = UID(185)
    elif mode == 'wrong-parent': o[193]['NSSuperview'] = UID(147)
    elif mode == 'wrong-control': o[199]['$class'] = o[147]['$class']
    elif mode == 'invalid-frame': o[155] = '{{129, 321}, {522, -17}}'
    elif mode == 'wrong-image': o[210]['NSClassName'] = UID(149)
    elif mode == 'duplicate-action': o[301]['NSSource'] = UID(195)
    else: o[309]['NSDestination'] = UID(199)
    w = decode(plistlib.dumps(a,fmt=plistlib.FMT_BINARY))
    if mode == 'renumber':
        assert w and w.window != orig.window and w.count == 3
        q = w.controls[0]
        assert q.uid != 193 and q.value == b'Finish Review' and q.frame.x == 401 and q.frame.h == 27
        assert q.target == w.owner and q.action == b'terminate:'
    else: assert w is None, mode
print('PASS: renumbered, reordered, resized and retitled dialog; nine malformed graphs refused')
