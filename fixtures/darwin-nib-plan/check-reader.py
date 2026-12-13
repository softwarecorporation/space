"""Independent plistlib oracle for the complete Space nib materialization plan."""
import ctypes as c
from collections import Counter
import hashlib
from pathlib import Path
import plistlib
import re
import sys

U = plistlib.UID
raw = Path(sys.argv[2]).read_bytes()
assert hashlib.sha256(raw).hexdigest() == '05db1252c7787601fbeed032835166ca0a97731317f760587c3509e57efb1e5e'


class Text(c.Structure):
    _fields_ = [('off', c.c_uint), ('len', c.c_uint)]


class Obj(c.Structure):
    _fields_ = [(k, c.c_ushort) for k in ('uid','parent','kind','flags')] + [('ordinal', c.c_uint),
        ('tag', c.c_int), ('frame', c.c_int*4)] + [(k,Text) for k in ('cls','value','key','on','mixed')]


class Link(c.Structure):
    _fields_ = [(k, c.c_ushort) for k in ('uid','kind','source','destination')] + [('label', Text)]


class Plan(c.Structure):
    _fields_ = [(k,c.c_uint) for k in ('owner','delegate','n','m')] + [('objects',Obj*208),('links',Link*192)]


class Control(c.Structure):
    _fields_ = [(k,c.c_uint) for k in ('uid','cell','kind','target')] + [
        ('frame',c.c_int*4),('value',c.c_char*256),('action',c.c_char*256)]


class Window(c.Structure):
    _fields_ = [(k,c.c_uint) for k in ('owner','delegate','window','content','count')] + [
        ('frame',c.c_int*4),('bounds',c.c_int*4),('title',c.c_char*256),('controls',Control*32)]


lib = c.CDLL(sys.argv[1]); plan = lib.darwin_nib_startup_plan
plan.argtypes = [c.c_char_p,c.c_uint,c.POINTER(Plan)]
lib.darwin_nib_project_window.argtypes = [c.c_char_p,c.POINTER(Plan),c.c_uint,c.POINTER(Window)]
lib.darwin_nib_window.argtypes = [c.c_char_p,c.c_uint,c.c_char_p,c.POINTER(Window)]
classes = ['NSCustomObject','NSMenu','NSMenuItem','NSWindowTemplate','NSView','NSTextField','NSButton',
           'NSImageView','NSTextFieldCell','NSButtonCell','NSImageCell','NSSearchField','NSSearchFieldCell','NSBox',
           'NSPopUpButton','NSClassSwapper','NSPopUpButtonCell','NSScrollView','NSClipView','NSOutlineView',
           'NSTableHeaderView','NSScroller','NSTableColumn','NSProgressIndicator','NSTreeController']


def run(blob, valid, editor_only=()):
    q = Plan(); c.memset(c.byref(q),0xa5,c.sizeof(q)); before = bytes(q)
    assert bool(plan(blob,len(blob),q)) == valid
    if not valid:
        assert bytes(q) == before
        return
    # The old delegate-only startup entry must not mistake a plan for a live graph.
    old = c.create_string_buffer(256)
    assert not lib.darwin_nib_launch_delegate(blob,len(blob),old,256)
    a = plistlib.loads(blob); o = a['$objects']; data = o[a['$top']['IB.objectdata'].data]
    get = lambda d,k: o[d[k].data]
    members = lambda d,k: [u.data for u in get(d,k)['NS.objects']]
    text = lambda t: blob[t.off:t.off+t.len].decode('ascii')
    def value(d,k):
        v = get(d,k); return v['NS.string'] if isinstance(v,dict) else v
    owner = data['NSRoot'].data; parents = dict(zip(members(data,'NSObjectsKeys'),members(data,'NSObjectsValues')))
    for uid in editor_only: parents.pop(uid,None)
    parents[owner] = 0
    assert q.owner == owner and q.n == len(parents)
    assert {x.uid:x.parent for x in q.objects[:q.n]} == parents
    expected = []
    for x in q.objects[:q.n]:
        v = o[x.uid]; cls = get(v,'$class')['$classname']; assert cls == classes[x.kind-1]
        p = o[x.parent]; ordinal = 0xffffffff
        if x.kind == 3: ordinal = members(p,'NSMenuItems').index(x.uid)
        if x.kind == 23:
            ordinal = members(p,'NSTableColumns').index(x.uid)
            assert text(x.value) == value(get(v,'NSHeaderCell'),'NSContents')
            assert text(x.key) == value(v,'NSIdentifier')
        if x.kind == 25:
            assert x.parent == owner and text(x.key) == value(v,'NSTreeContentChildrenKey')
            assert not (x.value.len or x.on.len or x.mixed.len)
        if x.kind in (6,7,8,12,14,15,16,18,19,20,21,22):
            child = v['NSSuperview'].data if x.kind==21 else x.uid
            ordinal = members(p,'NSSubviews').index(child)
        assert ordinal == x.ordinal
        assert text(x.cls) == (value(v,'NSClassName') if x.kind in (1,16) else value(v,'NSWindowClass') if x.kind==4 else '')
        flags = int(v.get('NSIsDisabled',False) or not v.get('NSEnabled',True)) + 2*int(v.get('NSIsSeparator',False))
        if x.kind==2 and v.get('NSNoAutoenable'): flags |= 32
        if x.kind==4 and x.uid in members(data,'NSVisibleWindows'): flags |= 64
        if x.kind==23 and 'NSTableViewArchivedReusableViewsKey' in p: flags |= 512
        if x.kind==3 and 'NSMenuItem' in o[parents[x.parent]]:
            selected = o[parents[x.parent]]['NSMenuItem'].data == x.uid
            assert v.get('NSState',0) == int(selected)
            if selected: flags |= 8
        if x.kind==10 and 'NSNormalImage' in v:
            assert text(x.on) == value(get(v,'NSNormalImage'),'NSResourceName')
        elif x.kind==10 and 'NSImageName' in get(v,'NSAlternateImage'):
            assert value(get(v,'NSAlternateImage'),'NSImageName')=='NSSwitch'
            flags = {67108864:4, -2080374784:12}[v['NSCellFlags']]
        assert x.flags == flags
        assert x.tag == v.get('NSTag',0)
        if x.kind in (2,3): assert text(x.value) == value(v,'NSTitle')
        if x.kind == 3:
            assert text(x.key) == value(v,'NSKeyEquiv')
            assert text(x.on) == value(get(v,'NSOnImage'),'NSResourceName')
            assert text(x.mixed) == value(get(v,'NSMixedImage'),'NSResourceName')
        if x.kind in (4,5,6,7,8,12,14,15,16,18,19,20,21,22):
            field = 'NSWindowRect' if x.kind==4 else 'NSFrameSize' if 'NSFrameSize' in v else 'NSFrame'
            geom = list(map(int,re.findall(r'-?\d+',value(v,field))))
            assert list(x.frame) == ([0,0]+geom if len(geom)==2 else geom)
        if x.kind == 4: assert text(x.value) == value(v,'NSWindowTitle')
        if x.kind in (9,10,13): assert text(x.value) == value(v,'NSContents')
        if x.kind == 10: assert text(x.key) == value(v,'NSKeyEquivalent')
        if x.kind == 11: assert text(x.value) == value(get(v,'NSContents'),'NSResourceName')
        if x.kind == 13: assert text(x.key) == value(v,'NSPlaceholderString')
        if x.kind == 14: assert not (x.value.len or x.key.len or x.on.len or x.mixed.len)
        if 'NSAction' in v and x.kind!=22: expected.append((0,3,x.uid,v['NSTarget'].data,value(v,'NSAction')))
    for uid in members(data,'NSConnections'):
        if uid in editor_only: continue
        v = o[uid]; outlet = get(v,'$class')['$classname']=='NSNibOutletConnector'
        if get(v,'$class')['$classname']=='NSNibBindingConnector':
            continue  # Checked on the tree, not in the action/outlet list.
        if get(v,'$class')['$classname']=='NSIBHelpConnector':
            target, = (x for x in q.objects[:q.n] if x.uid==v['NSDestination'].data)
            assert text(target.mixed)==value(v,'NSMarker')
            continue
        expected.append((uid,1 if outlet else 2,v['NSSource'].data,v.get('NSDestination',U(0)).data,value(v,'NSLabel')))
    actual = [(l.uid,l.kind,l.source,l.destination,text(l.label)) for l in q.links[:q.m]]
    assert sorted(actual)==sorted(expected) and q.delegate==next(d for _,k,s,d,t in expected if k==1 and s==owner and t=='delegate')
    return q


base = run(raw,True); assert base.n==54 and base.m==51
responder = plistlib.loads(raw)
del responder['$objects'][264]['NSDestination']
run(plistlib.dumps(responder,fmt=plistlib.FMT_BINARY),True)
visible = plistlib.loads(raw)
visible['$objects'][5]['NS.objects'].append(U(147))
startup = plistlib.dumps(visible,fmt=plistlib.FMT_BINARY)
run(startup,True)
if len(sys.argv)>3: (Path(sys.argv[3])/'Visible.nib').write_bytes(startup)
a = plistlib.loads(raw); o = a['$objects']

# Report the identity-bearing records, not just a count of NSDictionarys.
# Also enumerate incoming UID edges, so a scalar/font/collection can be
# traced to its reason for being in the archive without renderer assumptions.
def references(v, field=''):
    if isinstance(v,U): yield field, v.data
    if isinstance(v,list):
        for i,w in enumerate(v): yield from references(w,f'{field}[{i}]')
    if isinstance(v,dict):
        for k,w in v.items(): yield from references(w,k)

incoming=[[] for _ in o]; pending=[a['$top']['IB.objectdata'].data]; seen=set()
while pending:
    u=pending.pop()
    if u in seen: continue
    seen.add(u)
    for field,dst in references(o[u]):
        incoming[dst].append(f'{u}.{field}'); pending.append(dst)
assert len(seen)==len(o)==434
owned={x.uid:x for x in base.objects[:base.n]}; connectors={x.uid:x for x in base.links[:base.m] if x.uid}
counts=Counter(); report=['uid\trole\tclass_or_value\tparent_or_endpoints\treferenced_by']
for u,v in enumerate(o):
    info=''; label=o[v['$class'].data]['$classname'] if isinstance(v,dict) and '$class' in v else repr(v)
    if u in owned:
        role='instance'; info=str(owned[u].parent)
        if 'NSClassName' in v: label+='('+o[v['NSClassName'].data]+')'
    elif u in connectors:
        l=connectors[u]; role='connector'; info=f'{l.source} {o[v["NSLabel"].data]} -> {l.destination}'
    elif isinstance(v,dict) and '$classname' in v: role='descriptor'; label=' / '.join(v['$classes'])
    elif u==0: role='nil'
    elif isinstance(v,str): role='string'
    elif isinstance(v,int): role='OID value'
    else: role='metadata'
    counts[role]+=1; report.append(f'{u}\t{role}\t{label}\t{info}\t{", ".join(incoming[u])}')
assert counts=={'instance':54,'connector':50,'descriptor':21,'nil':1,'string':149,'OID value':104,'metadata':55}
if len(sys.argv)>4: Path(sys.argv[4]).write_text('\n'.join(report)+'\n')

# Change ownership enumeration, visual order, names and selectors; then permute
# every non-null UID (including the IB.objectdata entry point and descriptors).
for k in (318,324,325,326,19,46,153,7): o[k]['NS.objects'].reverse()
o[10]='RenamedController'; o[269]='AlternateUpdater'; o[270]='fetchUpdates:'; o[196]['NS.string']='Close This Window'
o[155]='{{12, 311}, {412, 19}}'
def reverse_uids(archive):
    objects=archive['$objects']
    def remap(v):
        if isinstance(v,U): return U(len(objects)-v.data) if v.data else v
        if isinstance(v,list): return list(map(remap,v))
        if isinstance(v,dict): return {k:remap(w) for k,w in v.items()}
        return v
    archive['$top']=remap(archive['$top'])
    archive['$objects']=[objects[0],*map(remap,reversed(objects[1:]))]
reverse_uids(a)
permuted=plistlib.dumps(a,fmt=plistlib.FMT_BINARY); alt=run(permuted,True)
assert alt.owner != base.owner and alt.delegate != base.delegate

# Grow only the reachable drag-type metadata. Reverse all UIDs too, so the
# root, descriptors, objects and connectors exercise the top of the table.
for rows in (513,1299,1536,1537):
    a=plistlib.loads(raw); o=a['$objects']; types=o[200]['NS.objects']
    for uid in range(len(o),rows):
        types.append(U(uid)); o.append(f't{uid}')
    expanded=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
    if rows>1536:
        run(expanded,False)
        continue
    assert run(expanded,True).n==54
    reverse_uids(a)
    high=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
    q=run(high,True)
    assert q.owner==rows-base.owner and q.n==54 and q.m==51
    if rows==1536:
        if len(sys.argv)>3: (Path(sys.argv[3])/'Expanded.nib').write_bytes(high)
        for src in (7,325):  # duplicate high connector or OID key
            broken=plistlib.loads(high)
            entries=broken['$objects'][rows-src]['NS.objects']; entries[1]=entries[0]
            run(plistlib.dumps(broken,fmt=plistlib.FMT_BINARY),False)
        refs=a['$objects'][rows-200]['NS.objects']
        for invalid in (U(rows),refs[-2]):  # out of range or detached row
            refs[-1]=invalid
            run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),False)

# A different graph size: one additional delegate-owned outlet requirement,
# with its object parented to File's Owner, and matching editor identities.
a=plistlib.loads(raw); o=a['$objects']; n=len(o)
o.extend([{'$class':o[9]['$class'],'NSClassName':U(n+1)}, 'PreferencesController',
          {'$class':o[8]['$class'],'NSSource':U(9),'NSLabel':U(n+3),'NSDestination':U(n)},
          'preferencesController', 310, 412])
o[318]['NS.objects'].append(U(n)); o[324]['NS.objects'].append(U(2)); o[7]['NS.objects'].append(U(n+2))
o[325]['NS.objects'].extend([U(n),U(n+2)]); o[326]['NS.objects'].extend([U(n+4),U(n+5)])
larger=run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),True); assert larger.n==55 and larger.m==52

# Cross slot 127 with independent identities, not just more metadata rows.
for objects,links in ((204,164),(208,192),(209,192),(208,193)):
    a=plistlib.loads(raw); o=a['$objects']
    for i in range(objects-base.n):
        uid=U(len(o)); o.append(dict(o[9]))
        o[318]['NS.objects'].append(uid); o[324]['NS.objects'].append(U(2))
        o[325]['NS.objects'].append(uid); o[326]['NS.objects'].append(U(len(o))); o.append(10000+i)
        if i<links-base.m:
            link=U(len(o)); o.extend([{'$class':o[8]['$class'],'NSSource':U(9),'NSLabel':U(len(o)+1),
                                      'NSDestination':uid},f'outlet{i}',20000+i])
            o[7]['NS.objects'].append(link); o[325]['NS.objects'].append(link); o[326]['NS.objects'].append(U(link.data+2))
    reverse_uids(a)
    blob=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
    q=run(blob,objects<=208 and links<=192)
    if q:
        assert (q.n,q.m)==(objects,links)
        if objects==208 and len(sys.argv)>3: (Path(sys.argv[3])/'Dense.nib').write_bytes(blob)

# Keep the original shared empty string intact. Only the second button gets Return.
a=plistlib.loads(raw); o=a['$objects']; key=U(len(o))
o.append('\r'); o[195]['NSKeyEquivalent']=key
returned=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
q=run(returned,True)
assert {x.uid:returned[x.key.off:x.key.off+x.key.len] for x in q.objects[:q.n] if x.kind==10} == {185:b'',195:b'\r'}
# Give the Return button a normal image, keeping the original shared font
# reachable through the first button. Exercise a non-gray RGB triple too.
del o[195]['NSAlternateImage']
o[195].update(NSButtonFlags=-2034745312,NSButtonFlags2=1,NSNormalImage=U(len(o)))
o.extend([dict(o[210],NSResourceName=U(len(o)+1)),'NSRefreshTemplate'])
o[193]['NSSubviews']=U(len(o)); o.append({'$class':U(55),'NS.objects':[]})
o[36]['NSImage']=o[195]['NSNormalImage']
o[14]['NSNoAutoenable']=True
o[43]['NSNoAutoenable']=False
o[157]['NSTextColor']=U(len(o)); o.append({'$class':U(168),'NSColorSpace':1,'NSRGB':b'0 0.75 1.0\0'})
imaged=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
run(imaged,True)
if len(sys.argv)>3: (Path(sys.argv[3])/'Return.nib').write_bytes(imaged)
for flags in (-2034745312,0x06b84020):
    o[195].update(NSButtonFlags=flags,NSButtonFlags2=129,NSCellFlags=0x24000000)
    run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),True)

key_bad = {
    'window title': lambda o: o[147].update(NSWindowTitle=key),
    'alternate contents': lambda o: o[195].update(NSAlternateContents=key),
    'drag type': lambda o: o[200]['NS.objects'].append(key),
    'menu equivalent': lambda o: o[36].update(NSKeyEquiv=key),
    'two Return buttons in one window': lambda o: o[185].update(NSKeyEquivalent=key),
    'alternate and normal image': lambda o: o[195].update(NSAlternateImage=U(190)),
    'image is a font': lambda o: o[36].update(NSImage=U(190)),
    'integer autoenable flag': lambda o: o[14].update(NSNoAutoenable=1),
    'invalid image class': lambda o: o[-4].update(NSClassName=U(149)),
    'empty image name': lambda o: o.__setitem__(-3,''),
    'nonempty button': lambda o: o[-2]['NS.objects'].append(U(154)),
    'checked image push button': lambda o: o[195].update(NSCellFlags=-2080374784),
    'gray plus RGB': lambda o: o[-1].update(NSWhite=b'1\0'),
}
for rgb in (b'0 1 0',b'0 1 0\0x',b'0. 1 0\0',b'0 1.1 0\0',b'0 1\0',b'0 1 0 1\0',b'0 nan 0\0'):
    key_bad[repr(rgb)]=lambda o,v=rgb: o[-1].update(NSRGB=v)
for control in ('\0','\t','\n','\x1b','\x7f','\r\n','x\r'):
    key_bad[repr(control)]=lambda o,v=control: o.__setitem__(key.data,v)
for desc,fn in key_bad.items():
    a=plistlib.loads(imaged); fn(a['$objects'])
    try: run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),False)
    except AssertionError as e: raise AssertionError(desc) from e

# Recreate the eight cells sharing Sloth's image source (UID 37), without
# taking a dependency on Sloth or replacing the two existing push buttons.
a=plistlib.loads(returned); o=a['$objects']; source=len(o)
o.extend([{'$class':U(source+2),'NSImageName':U(source+1)},'NSSwitch',
          {'$classname':'NSButtonImageSource','$classes':['NSButtonImageSource','NSObject']}])
titles=['Home Folder Only','Unix Sockets','Directories','IP Sockets',
        'Regular Files','Applications Only','Pipes','Devices']
cells=[]
for title in titles:
    view=len(o); cell=view+1; cells.append(cell)
    control=dict(o[182],NSAllowsLogicalLayoutDirection=False,NSCell=U(cell))
    del control['NSHuggingPriority']
    checked=title in ('Directories','Regular Files')
    button=dict(o[185],NSControlView=U(view),NSContents=U(view+2),NSAlternateImage=U(source),
                NSButtonFlags=1211650304,NSButtonFlags2=2,NSCellFlags2=131072,
                NSCellFlags=-2080374784 if checked else 67108864)
    o.extend([control,button,title,view,cell])
    o[153]['NS.objects'].append(U(view))
    o[318]['NS.objects'].extend([U(view),U(cell)]); o[324]['NS.objects'].extend([U(152),U(view)])
    o[325]['NS.objects'].extend([U(view),U(cell)]); o[326]['NS.objects'].extend([U(view+3),U(view+4)])
switches=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
assert run(switches,True).n==70
if len(sys.argv)>3: (Path(sys.argv[3])/'Switches.nib').write_bytes(switches)
reverse_uids(a)
run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),True)

first=cells[0]
switch_bad = {
    'unknown image': lambda o: o.__setitem__(source+1,'NSRadioButton'),
    'wrong image class': lambda o: o[source+2].update({'$classname':'NSImage'}),
    'wrong image chain': lambda o: o[source+2]['$classes'].insert(1,'NSImage'),
    'missing image name': lambda o: o[source].pop('NSImageName'),
    'extra image field': lambda o: o[source].update(NSName=U(source+1)),
    'inline image name': lambda o: o[source].update(NSImageName='NSSwitch'),
    'image as support font': lambda o: o[first].update(NSSupport=U(source)),
    'font as switch image': lambda o: o[first].update(NSAlternateImage=U(190)),
    'switch image on push button': lambda o: o[185].update(NSAlternateImage=U(source)),
    'missing push priority': lambda o: o[182].pop('NSHuggingPriority'),
    'checked push button': lambda o: o[185].update(NSCellFlags=-2080374784),
    'switch alternate title': lambda o: o[first].update(NSAlternateContents=o[first]['NSContents']),
    'switch key': lambda o: o[first].update(NSKeyEquivalent=o[first]['NSContents']),
    'unknown button flags': lambda o: o[first].update(NSButtonFlags=1211650305),
    'unknown button flags 2': lambda o: o[first].update(NSButtonFlags2=129),
    'unknown cell flags 2': lambda o: o[first].update(NSCellFlags2=0),
    'unknown off state': lambda o: o[first].update(NSCellFlags=0),
    'unknown on state': lambda o: o[cells[2]].update(NSCellFlags=-2080374783),
    'wide state': lambda o: o[first].update(NSCellFlags=(1<<32)+67108864),
}
for desc,fn in switch_bad.items():
    a=plistlib.loads(switches); fn(a['$objects']); blob=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
    try: run(blob,False)
    except AssertionError as e: raise AssertionError(desc) from e
    if desc=='unknown on state' and len(sys.argv)>3: (Path(sys.argv[3])/'BadSwitch.nib').write_bytes(blob)

# Sloth rows 61, 63, 78, 81–83. Only the field and its cell have editor
# identities. The two private button actions must not become plan links.
a=plistlib.loads(switches); o=a['$objects']
def add(record):
    o.append(record)
    return U(len(o)-1)

field,search=len(o),len(o)+1
o.extend([{},{}])
o[field].update({'$class':add({'$classname':'NSSearchField','$classes':['NSSearchField',*o[173]['$classes']]}),
                 'NSCell':U(search),'NSFrame':add('{{120, 200}, {151, 22}}'),'NSAllowsLogicalLayoutDirection':False,
                 'NSNextResponder':U(152),'NSViewIsLayerTreeHost':True,'NSSuperview':U(152),'NSNibTouchBar':U(0),
                 'NSvFlags':265,'NSEnabled':True,'NSTextFieldAlignmentRectInsetsVersion':2})
attrs=add({'$class':add({'$classname':'NSMutableDictionary','$classes':['NSMutableDictionary','NSDictionary','NSObject']}),
           'NS.keys':[add('NSAccessibilityEncodedAttributesValueType'),add('AXDescription')],
           'NS.objects':[add(1),add('cancel')]})
private={'$class':U(191),'NSKeyEquivalent':U(37),'NSPeriodicDelay':400,'NSPeriodicInterval':75,
         'NSTarget':U(search),'NSButtonFlags2':0,'NSButtonFlags':138428416,'NSCellFlags2':0}
go=add(dict(private,NSCellFlags=0,NSContents=add('search'),NSAction=add('_searchFieldSearch:')))
cancel=add(dict(private,NSCellFlags=-2147483648,NSAction=add('_searchFieldCancel:'),
                NSAccessibilityOverriddenAttributes=add({'$class':U(55),'NS.objects':[attrs]})))
o[search].update({'$class':add({'$classname':'NSSearchFieldCell','$classes':['NSSearchFieldCell',*o[172]['$classes']]}),
                  'NSCancelButtonCell':cancel,'NSSearchButtonCell':go,'NSCellFlags':342884417,'NSCellFlags2':1088,
                  'NSTextBezelStyle':1,'NSSearchFieldFlags':b'\x06\0\0\0','NSControlView':U(field),
                  'NSContents':add('needle'),'NSPlaceholderString':add('Search Filter'),'NSTextColor':U(169),
                  'NSSupport':U(180),'NSAutomaticTextCompletionStored':True,'NSMaximumRecents':255,'NSBackgroundColor':U(164)})
o[153]['NS.objects'].append(U(field))
o[318]['NS.objects'].extend([U(field),U(search)]); o[324]['NS.objects'].extend([U(152),U(field)])
o[325]['NS.objects'].extend([U(field),U(search)]); o[326]['NS.objects'].extend([add(field),add(search)])
searched=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
q=run(searched,True); assert q.n==72 and q.m==51
if len(sys.argv)>3: (Path(sys.argv[3])/'Search.nib').write_bytes(searched)
o[o[search]['NSContents'].data]=''
reverse_uids(a)
run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),True)

search_bad = {
    'wrong search target': lambda o: o[go.data].update(NSTarget=U(field)),
    'wrong cancel target': lambda o: o[cancel.data].update(NSTarget=U(157)),
    'wrong search selector': lambda o: o.__setitem__(o[go.data]['NSAction'].data,'_searchFieldCancel:'),
    'wrong cancel selector': lambda o: o.__setitem__(o[cancel.data]['NSAction'].data,'_searchFieldSearch:'),
    'short search flags': lambda o: o[search].update(NSSearchFieldFlags=b'\x06'),
    'unknown search flags': lambda o: o[search].update(NSSearchFieldFlags=b'\x06\0\0\x01'),
    'integer search flags': lambda o: o[search].update(NSSearchFieldFlags=6),
    'wrong accessibility key': lambda o: o.__setitem__(o[attrs.data]['NS.keys'][1].data,'AXTitle'),
    'wrong accessibility type': lambda o: o.__setitem__(o[attrs.data]['NS.objects'][0].data,2),
    'text accessibility type': lambda o: o.__setitem__(o[attrs.data]['NS.objects'][0].data,'1'),
    'numeric description': lambda o: o.__setitem__(o[attrs.data]['NS.objects'][1].data,1),
    'swapped accessibility values': lambda o: o[attrs.data]['NS.objects'].reverse(),
    'wrong search cell': lambda o: o[field].update(NSCell=U(157)),
    'wrong search control': lambda o: o[search].update(NSControlView=U(154)),
}
for desc,fn in search_bad.items():
    a=plistlib.loads(searched); fn(a['$objects']); blob=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
    try: run(blob,False)
    except AssertionError as e: raise AssertionError(desc) from e
    if desc=='wrong search target' and len(sys.argv)>3: (Path(sys.argv[3])/'BadSearch.nib').write_bytes(blob)

# Fill the content view with independent text fields. Keep the hidden twin
# eligible for detached lookup so visibility alone accounts for the refusal.
a=plistlib.loads(raw); o=a['$objects']; views=o[153]['NS.objects']
while len(views)<32:
    view=add(dict(o[154]))
    cell=add(dict(o[157],NSControlView=view))
    o[view.data]['NSCell']=cell
    views.append(view)
    for uid,parent in ((view,U(152)),(cell,view)):
        o[318]['NS.objects'].append(uid); o[324]['NS.objects'].append(parent)
        o[325]['NS.objects'].append(uid); o[326]['NS.objects'].append(add(uid.data))
views.reverse()  # Projection follows NSSubviews, not ownership or UID order.
outlet=o[o[146]['NSLabel'].data].encode()
hidden=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
assert lib.darwin_nib_window(hidden,len(hidden),outlet,Window())
o[5]['NS.objects'].append(U(147))
live=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
q=run(live,True); window=Window()
assert lib.darwin_nib_project_window(live,q,147,window)
assert (window.window,window.content,window.count)==(147,152,32)
assert [(v.uid,v.cell) for v in window.controls]==[(u.data,o[u.data]['NSCell'].data) for u in views]
assert not lib.darwin_nib_window(live,len(live),outlet,Window())

# Sloth rows 97–107. Both separators share one private title cell; only
# the boxes enter the view hierarchy, ownership table and OID map.
a=plistlib.loads(searched); o=a['$objects']
box_class=add({'$classname':'NSBox','$classes':['NSBox',*o[215]['$classes']]})
offsets=add('{5, 5}')
title_cell=add({'$class':U(172),'NSCellFlags':67108864,'NSCellFlags2':134217728,'NSSupport':U(180),
                'NSBackgroundColor':U(164),'NSTextColor':U(169),'NSContents':add('Title')})
for frame,priority in (('{{408, 160}, {5, 48}}','{750, 250}'),('{{120, 180}, {151, 5}}','{250, 750}')):
    children=add({'$class':U(55),'NS.objects':[]})
    box=add({'$class':box_class,'NSBoxType':2,'NSBorderType':3,'NSTransparent':False,'NSvFlags':268,
             'NSTitlePosition':2,'NSTitleCell':title_cell,'NSOffsets':offsets,'NSHuggingPriority':add(priority),
             'NSFrame':add(frame),'NSSubviews':children,'NSSuperview':U(152),'NSNextResponder':U(152),'NSNibTouchBar':U(0)})
    o[153]['NS.objects'].append(box)
    o[318]['NS.objects'].append(box); o[324]['NS.objects'].append(U(152))
    o[325]['NS.objects'].append(box); o[326]['NS.objects'].append(add(box.data))
boxes=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
q=run(boxes,True); assert q.n==74 and q.m==51
if len(sys.argv)>3: (Path(sys.argv[3])/'Boxes.nib').write_bytes(boxes)
reverse_uids(a)
run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),True)

box_bad = {
    'wrong box type': lambda o: o[box.data].update(NSBoxType=0),
    'nonempty separator': lambda o: o[children.data]['NS.objects'].append(U(field)),
    'wrong title class': lambda o: o[title_cell.data].update({'$class':U(191)}),
    'orphaned title': lambda o: o.append(o[title_cell.data].copy()),
}
for desc,fn in box_bad.items():
    a=plistlib.loads(boxes); fn(a['$objects'])
    try: run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),False)
    except AssertionError as e: raise AssertionError(desc) from e

# Sloth rows 182–243 without gestures or table data. The header clip and
# corner have visual positions but no editor identities or OIDs.
a=plistlib.loads(returned); o=a['$objects']
scroll,clip,outline,header,aux,corner,hbar,vbar=[add({}) for _ in range(8)]
def scroll_class(name,*bases):
    return add({'$classname':name,'$classes':[name,*bases,*o[215]['$classes']]})

def scroll_view(uid,cls,parent,frame,flags=256,**fields):
    geometry='NSFrame' if frame.startswith('{{') else 'NSFrameSize'
    o[uid.data].update({'$class':cls,geometry:add(frame),'NSvFlags':flags,'NSNibTouchBar':U(0),
                        'NSSuperview':parent,'NSNextResponder':parent,**fields})

def subviews(*children):
    return add({'$class':U(55),'NS.objects':list(children)})

visual=subviews(clip,aux,hbar,corner,vbar)
scroll_view(scroll,scroll_class('NSScrollView'),U(152),'{{22, 81}, {850, 469}}',274,
            NSContentView=clip,NSHScroller=hbar,NSVScroller=vbar,NSHeaderClipView=aux,NSCornerView=corner,
            NSNextKeyView=clip,NSSubviews=visual,NSsFlags=133682,NSViewIsLayerTreeHost=True,
            NSMaxMagnification=4.0,NSMinMagnification=0.25,NSMagnification=1.0,
            NSScrollAmts=b'A \0\0A \0\0A\x98\0\0A\x98\0\0')
clip_class=scroll_class('NSClipView')
scroll_view(clip,clip_class,scroll,'{{1, 0}, {848, 468}}',NSBounds=add('{{0, -23}, {848, 468}}'),
            NSDocView=outline,NSNextKeyView=outline,NSSubviews=subviews(outline),NScvFlags=2,
            NSViewIsLayerTreeHost=True,NSAutomaticallyAdjustsContentInsets=True)
null_source=add('$null')
scroll_view(outline,scroll_class('NSOutlineView','NSTableView','NSControl'),clip,'{848, 445}',
            NSDelegate=null_source,NSDataSource=null_source,NSBackgroundColor=U(164),NSGridColor=U(169),
            NSSubviews=subviews(),NSHeaderView=header,NSCornerView=corner,NSControlAllowsExpansionToolTips=True,
            NSColumnAutoresizingStyle=1,NSAllowsLogicalLayoutDirection=False,NSDraggingSourceMaskForNonLocal=0,
            NSTableViewDraggingDestinationStyle=0,NSViewIsLayerTreeHost=True,NSIntercellSpacingHeight=2.0,
            NSRowHeight=17.0,NSTvFlags=-624918528,NSDraggingSourceMaskForLocal=-1,NSIntercellSpacingWidth=3.0,
            NSTableViewGroupRowStyle=1,NSAllowsTypeSelect=True,NSOutineViewStronglyReferencesItems=True)
scroll_view(header,scroll_class('NSTableHeaderView'),aux,'{848, 17}',NSTableView=outline,
            NSReuseIdentifierKey=add('processes'))
scroll_view(aux,clip_class,scroll,'{{1, 0}, {848, 23}}',NSDocView=header,NSNextKeyView=header,
            NSSubviews=subviews(header),NSAutomaticallyAdjustsContentInsets=True)
scroll_view(corner,scroll_class('_NSCornerView'),scroll,'{15, 20}',-2147483392)
bar_class=scroll_class('NSScroller','NSControl'); selector=add('_doScroller:')
for bar,frame in ((hbar,'{{1, 119}, {223, 15}}'),(vbar,'{{224, 17}, {15, 102}}')):
    scroll_view(bar,bar_class,scroll,frame,-2147483392,NSAllowsLogicalLayoutDirection=False,
                NSControlTarget=scroll,NSTarget=scroll,NSAction=selector,NSControlAction=selector)
o[hbar.data]['NSsFlags']=1
o[153]['NS.objects'].append(scroll)
for uid,parent in ((scroll,U(152)),(clip,scroll),(outline,clip),(header,scroll),(hbar,scroll),(vbar,scroll)):
    o[318]['NS.objects'].append(uid); o[324]['NS.objects'].append(parent)
    o[325]['NS.objects'].append(uid); o[326]['NS.objects'].append(add(uid.data))
scrolled=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
q=run(scrolled,True); assert q.n==60 and q.m==51
if len(sys.argv)>3: (Path(sys.argv[3])/'Scroll.nib').write_bytes(scrolled)
reverse_uids(a)
run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),True)

scroll_bad = {
    'live outline delegate': lambda o: o[outline.data].update(NSDelegate=U(9)),
    'named data source': lambda o: o[outline.data].update(NSDataSource=U(149)),
    'grid color is a font': lambda o: o[outline.data].update(NSGridColor=U(190)),
    'wrong header table': lambda o: o[header.data].update(NSTableView=clip),
    'wrong outline header': lambda o: o[outline.data].update(NSHeaderView=aux),
    'wrong outline corner': lambda o: o[outline.data].update(NSCornerView=header),
    'wrong clip document': lambda o: o[clip.data].update(NSDocView=header),
    'wrong header document': lambda o: o[aux.data].update(NSDocView=outline),
    'wrong header superview': lambda o: o[header.data].update(NSSuperview=scroll),
    'wrong corner responder': lambda o: o[corner.data].update(NSNextResponder=clip),
    'wrong header owner': lambda o: o[324]['NS.objects'].__setitem__(o[318]['NS.objects'].index(header),clip),
    'wrong outline owner': lambda o: o[324]['NS.objects'].__setitem__(o[318]['NS.objects'].index(outline),scroll),
    'duplicate visual child': lambda o: o[visual.data]['NS.objects'].append(aux),
    'duplicate scroller': lambda o: o[visual.data]['NS.objects'].__setitem__(4,hbar),
    'aliased clips': lambda o: o[scroll.data].update(NSHeaderClipView=clip),
    'aliased scrollers': lambda o: o[scroll.data].update(NSVScroller=hbar),
    'wrong scroller target': lambda o: o[hbar.data].update(NSTarget=clip),
    'wrong control target': lambda o: o[vbar.data].update(NSControlTarget=clip),
    'wrong control action': lambda o: o[hbar.data].update(NSControlAction=U(270)),
    'wrong scroller action': lambda o: o.__setitem__(selector.data,'scroll:'),
    'wrong scroller chain': lambda o: o[bar_class.data]['$classes'].remove('NSControl'),
}
for desc,fn in scroll_bad.items():
    a=plistlib.loads(scrolled); fn(a['$objects']); blob=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
    try: run(blob,False)
    except AssertionError as e: raise AssertionError(desc) from e
    if desc=='wrong header table' and len(sys.argv)>3: (Path(sys.argv[3])/'BadScroll.nib').write_bytes(blob)

# The outline's inline delegate and data source remain null. Only the
# connectors wire the controller and the two independently owned menus.
a=plistlib.loads(scrolled); o=a['$objects']
def scroll_outlet(source,target,label):
    link=add({'$class':U(12),'NSSource':source,'NSDestination':target,'NSLabel':add(label)})
    o[7]['NS.objects'].append(link)
    o[325]['NS.objects'].append(link); o[326]['NS.objects'].append(add(link.data))
    return link.data

scroll_links=[(header,U(43),'menu'),(outline,U(14),'menu'),
              (outline,U(9),'delegate'),(outline,U(9),'dataSource')]
scroll_ids=[scroll_outlet(*spec) for spec in scroll_links]
wired_scroll=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
for reverse in (False,True):
    if reverse: reverse_uids(a)
    blob=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
    q=run(blob,True); assert (q.n,q.m)==(60,55)
    remap=lambda u: len(o)-u if reverse else u
    expected={remap(uid):(1,remap(src.data),remap(dst.data),label.encode())
              for uid,(src,dst,label) in zip(scroll_ids,scroll_links)}
    assert {l.uid:(l.kind,l.source,l.destination,blob[l.label.off:l.label.off+l.label.len])
            for l in q.links[:q.m] if l.source in (remap(header.data),remap(outline.data))}==expected
if len(sys.argv)>3: (Path(sys.argv[3])/'ScrollOutlets.nib').write_bytes(wired_scroll)

scroll_refusals=0
for uid,(src,dst,label) in zip(scroll_ids,scroll_links):
    mutations={
        'duplicate': lambda link: scroll_outlet(src,dst,label),
        'wrong source': lambda link: link.update(NSSource=scroll if label=='menu' else header),
        'wrong target': lambda link: link.update(NSDestination=U(9) if label=='menu' else U(14)),
        'wrong label': lambda link: o.__setitem__(link['NSLabel'].data,'other'),
        'owner target': lambda link: link.update(NSDestination=U(2)),
    }
    for desc,fn in mutations.items():
        a=plistlib.loads(wired_scroll); o=a['$objects']; fn(o[uid])
        try: run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),False)
        except AssertionError as e: raise AssertionError((src,label,desc)) from e
        scroll_refusals+=1

# Sloth rows 197–215. Only the column and data cell have editor identities.
# The cell's control is the outline, not its owner.
a=plistlib.loads(scrolled); o=a['$objects']
header_cell=add({'$class':add({'$classname':'NSTableHeaderCell','$classes':['NSTableHeaderCell',*o[172]['$classes']]}),
                 'NSCellFlags':612368448,'NSCellFlags2':268437504,'NSSupport':U(180),
                 'NSBackgroundColor':U(164),'NSTextColor':U(169),'NSContents':add('Processes')})
data_cell=add({'$class':U(172),'NSControlView':outline,'NSCellFlags':874512449,'NSCellFlags2':268437504,
               'NSSupport':U(190),'NSBackgroundColor':U(164),'NSTextColor':U(169),'NSContents':add('Text Cell')})
sort_key=add('name'); sort_selector=add('compare:')
sort=add({'$class':add({'$classname':'NSSortDescriptor','$classes':['NSSortDescriptor','NSObject']}),
          'NSAscending':True,'NSKey':sort_key,'NSSelector':sort_selector})
column=add({'$class':add({'$classname':'NSTableColumn','$classes':['NSTableColumn','NSObject']}),
            'NSTableView':outline,'NSHeaderCell':header_cell,'NSDataCell':data_cell,'NSIdentifier':add('children'),
            'NSSortDescriptorPrototype':sort,'NSIsResizeable':True,'NSResizingMask':1,
            'NSMinWidth':40.0,'NSWidth':845.0,'NSMaxWidth':10000.0})
columns=add({'$class':U(55),'NS.objects':[column]})
o[outline.data]['NSTableColumns']=columns
for uid,parent in ((column,outline),(data_cell,column)):
    o[318]['NS.objects'].append(uid); o[324]['NS.objects'].append(parent)
    o[325]['NS.objects'].append(uid); o[326]['NS.objects'].append(add(uid.data))
column_blob=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
q=run(column_blob,True); assert q.n==62 and q.m==51
if len(sys.argv)>3: (Path(sys.argv[3])/'Column.nib').write_bytes(column_blob)
o[sort_key.data]='children'  # A sort key may match the column identifier.
o[column.data].update(NSWidth=40.0)
reverse_uids(a)
run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),True)

column_bad = {
    'duplicate column': lambda o: o[columns.data]['NS.objects'].append(column),
    'wrong column owner': lambda o: o[324]['NS.objects'].__setitem__(o[318]['NS.objects'].index(column),clip),
    'wrong data cell owner': lambda o: o[324]['NS.objects'].__setitem__(o[318]['NS.objects'].index(data_cell),outline),
    'wrong column table': lambda o: o[column.data].update(NSTableView=header),
    'wrong data cell control': lambda o: o[data_cell.data].update(NSControlView=column),
    'wrong sort selector': lambda o: o.__setitem__(sort_selector.data,'sort:'),
    'selector as sort key': lambda o: o.__setitem__(sort_key.data,'children:'),
    'missing sort key': lambda o: o.__setitem__(sort_key.data,''),
    'nonfinite width': lambda o: o[column.data].update(NSWidth=float('nan')),
    'unbounded maximum': lambda o: o[column.data].update(NSMaxWidth=float('inf')),
    'negative minimum width': lambda o: o[column.data].update(NSMinWidth=-1.0),
    'below minimum width': lambda o: o[column.data].update(NSWidth=39.0),
    'above maximum width': lambda o: o[column.data].update(NSMaxWidth=844.0),
}
for desc,fn in column_bad.items():
    a=plistlib.loads(column_blob); fn(a['$objects'])
    try: run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),False)
    except AssertionError as e: raise AssertionError(desc) from e

# Sloth rows 220–225: the reusable cell is a separate keyed archive, not
# additional objects or connections in the startup graph. Build it from scratch.
o=['$null']
def descriptor(name,*bases):
    return add({'$classname':name,'$classes':[name,*bases,'NSObject']})

ib,root,app,row,image,label=[add({}) for _ in range(6)]
array=descriptor('NSArray'); mutable=descriptor('NSMutableArray','NSArray'); sets=descriptor('NSMutableSet','NSSet')
def collection(cls,*refs):
    return add({'$class':cls,'NS.objects':list(refs)})

custom=descriptor('NSCustomObject')
o[root.data]={'$class':custom,'NSClassName':add('NSObject')}
o[app.data]={'$class':custom,'NSClassName':add('NSApplication')}
children=collection(mutable,image,label); reuse_id=add('children')
o[row.data]={'$class':descriptor('NSTableCellView','NSView','NSResponder'),'NSSubviews':children,
             'NSFrame':add('{{0, 0}, {845, 17}}'),'NSReuseIdentifierKey':reuse_id,
             'NSNextResponder':U(0),'NSNibTouchBar':U(0),'NSvFlags':274}
control={'NSSuperview':row,'NSNextResponder':row,'NSNibTouchBar':U(0),'NSEnabled':True,
         'NSAllowsLogicalLayoutDirection':False}
picture=add({'$class':descriptor('NSImageCell','NSCell'),'NSCellFlags':0,'NSCellFlags2':33554432,
             'NSAlign':0,'NSStyle':0,'NSScale':0,'NSAnimates':False})
o[image.data]={'$class':descriptor('NSImageView','NSControl','NSView','NSResponder'),**control,
               'NSFrame':add('{{2, 0}, {17, 17}}'),'NSCell':picture,'NSSubviews':collection(mutable),
               'NSDragTypes':collection(sets,add('public.png')),'NSHuggingPriority':add('{251, 251}'),
               'NSvFlags':300,'NSEditable':True,'NSPlaceholderImage':U(0)}
font=add({'$class':descriptor('NSFont'),'NSName':add('Helvetica'),'NSSize':13.0,'NSfFlags':1044})
color=descriptor('NSColor')
caption=add({'$class':descriptor('NSTextFieldCell','NSActionCell','NSCell'),'NSControlView':label,
             'NSCellFlags':67108928,'NSCellFlags2':272635904,'NSSupport':font,'NSContents':add(''),
             'NSBackgroundColor':add({'$class':color,'NSColorSpace':3,'NSWhite':b'1\0'}),
             'NSTextColor':add({'$class':color,'NSColorSpace':3,'NSWhite':b'0\0'})})
o[label.data]={'$class':descriptor('NSTextField','NSControl','NSView','NSResponder'),**control,
               'NSFrame':add('{{24, 0}, {821, 17}}'),'NSCell':caption,'NSvFlags':266,
               'NSAntiCompressionPriority':add('{250, 750}'),'NSTextFieldAlignmentRectInsetsVersion':2}
outlet_class=descriptor('NSNibOutletConnector','NSNibConnector')
binding_class=descriptor('NSNibBindingConnector','NSNibConnector'); binding=add('value')
def value_binding(source,path):
    return add({'$class':binding_class,'NSSource':source,'NSDestination':row,'NSNibBindingConnectorVersion':2,
                'NSBinding':binding,'NSKeyPath':add(path),'NSLabel':add('value: '+path)})

image_out=add({'$class':outlet_class,'NSSource':row,'NSDestination':image,'NSLabel':add('imageView')})
text_out=add({'$class':outlet_class,'NSSource':row,'NSDestination':label,'NSLabel':add('textField')})
text_link=value_binding(label,'objectValue.displayname'); image_link=value_binding(image,'objectValue.image')
connections=collection(mutable,image_out,text_out,text_link,image_link)
keys=collection(array,row,image,picture,label,caption,app); parents=collection(array,root,row,image,row,label,root)
oid_keys=collection(array,root,*o[keys.data]['NS.objects'],*o[connections.data]['NS.objects'])
oid_values=collection(array,*(add(i+1) for i in range(len(o[oid_keys.data]['NS.objects']))))
visible=collection(sets); accessibility=collection(mutable); empty=collection(array)
o[ib.data]={'$class':descriptor('NSIBObjectData'),'NSRoot':root,'NSConnections':connections,
            'NSObjectsKeys':keys,'NSObjectsValues':parents,'NSOidsKeys':oid_keys,'NSOidsValues':oid_values,
            'NSVisibleWindows':visible,'NSAccessibilityConnectors':accessibility,
            'NSAccessibilityOidsKeys':empty,'NSAccessibilityOidsValues':empty}
nested=plistlib.dumps({'$version':100000,'$archiver':'NSKeyedArchiver','$objects':o,
                      '$top':{'IB.objectdata':ib,'IB.systemFontUpdateVersion':1}},fmt=plistlib.FMT_BINARY)

a=plistlib.loads(column_blob); o=a['$objects']
pan_action=add('_panWithGestureRecognizer:')
pan=add({'$class':descriptor('NSPanGestureRecognizer','NSGestureRecognizer'),
         'NSGestureRecognizer.allowedTouchTypes':1,'NSGestureRecognizer.target':scroll,
         'NSGestureRecognizer.action':pan_action,'NSPanGestureRecognizer.numberOfTouchesRequired':1,
         'NSPanGestureRecognizer.buttonMask':0})
gestures=collection(descriptor('NSArray'),pan)
o[scroll.data]['NSGestureRecognizers']=gestures
without_map=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
payload=add(nested); blobs=collection(descriptor('NSArray'))
nib=add({'$class':descriptor('NSNib'),'NSNibFileData':payload,'NSNibFileIsKeyed':True,
         'NSNibFileUseParentBundle':True,'NSNibFileImages':U(0),'NSNibFileSounds':U(0),
         'NSNibFileImageBlobs':blobs,'NSNibFileSoundBlobs':blobs})
templates=add({'$class':descriptor('NSMutableDictionary','NSDictionary'),
               'NS.keys':[o[column.data]['NSIdentifier']],'NS.objects':[nib]})
o[outline.data]['NSTableViewArchivedReusableViewsKey']=templates
reusable=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
q=run(reusable,True); assert (q.n,q.m)==(62,51)
if len(sys.argv)>3: (Path(sys.argv[3])/'Reusable.nib').write_bytes(reusable)
inner=plistlib.loads(nested); reverse_uids(inner)
o[payload.data]=plistlib.dumps(inner,fmt=plistlib.FMT_BINARY); reverse_uids(a)
run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),True)

def extra_connector(o):
    extra=U(len(o)); o.append(dict(o[image_out.data]))
    o[connections.data]['NS.objects'].append(extra)
    o[oid_keys.data]['NS.objects'].append(extra)
    o[oid_values.data]['NS.objects'].append(U(len(o))); o.append(12)

nested_bad = {
    'wrong row owner': lambda o: o[parents.data]['NS.objects'].__setitem__(0,app),
    'wrong image cell owner': lambda o: o[parents.data]['NS.objects'].__setitem__(2,row),
    'duplicate nested OID': lambda o: o.__setitem__(o[oid_values.data]['NS.objects'][1].data,1),
    'wrong nested OID key': lambda o: o[oid_keys.data]['NS.objects'].__setitem__(-1,row),
    'visible nested window': lambda o: o[visible.data]['NS.objects'].append(row),
    'nested accessibility': lambda o: o[accessibility.data]['NS.objects'].append(text_out),
    'duplicate row subview': lambda o: o[children.data]['NS.objects'].__setitem__(1,image),
    'wrong label superview': lambda o: o[label.data].update(NSSuperview=image),
    'wrong text cell control': lambda o: o[caption.data].update(NSControlView=image),
    'wrong reuse identifier': lambda o: o.__setitem__(reuse_id.data,'siblings'),
    'wrong outlet destination': lambda o: o[image_out.data].update(NSDestination=label),
    'wrong binding source': lambda o: o[image_link.data].update(NSSource=label),
    'wrong binding destination': lambda o: o[text_link.data].update(NSDestination=root),
    'wrong binding version': lambda o: o[text_link.data].update(NSNibBindingConnectorVersion=1),
    'wrong binding name': lambda o: o.__setitem__(binding.data,'title'),
    'wrong binding label': lambda o: o.__setitem__(o[text_link.data]['NSLabel'].data,'value: objectValue.image'),
    'wrong image key path': lambda o: o.__setitem__(o[image_link.data]['NSKeyPath'].data,'objectValue.icon'),
    'unexpected connector': extra_connector,
}
def wrong_path(o):
    link=o[text_link.data]
    o[link['NSKeyPath'].data]='objectValue.title'; o[link['NSLabel'].data]='value: objectValue.title'

nested_bad['unsupported matching path']=wrong_path
reusable_bad = {
    'duplicate gesture': lambda o: o[gestures.data]['NS.objects'].append(pan),
    'wrong gesture target': lambda o: o[pan.data].update({'NSGestureRecognizer.target':outline}),
    'wrong gesture selector': lambda o: o.__setitem__(pan_action.data,'terminate:'),
    'wrong touch types': lambda o: o[pan.data].update({'NSGestureRecognizer.allowedTouchTypes':2}),
    'wrong touch count': lambda o: o[pan.data].update({'NSPanGestureRecognizer.numberOfTouchesRequired':2}),
    'wrong button mask': lambda o: o[pan.data].update({'NSPanGestureRecognizer.buttonMask':1}),
    'wrong dictionary key': lambda o: o[templates.data].update({'NS.keys':[sort_key]}),
    'unkeyed template': lambda o: o[nib.data].update(NSNibFileIsKeyed=False),
    'external bundle': lambda o: o[nib.data].update(NSNibFileUseParentBundle=False),
    'unexpected images': lambda o: o[nib.data].update(NSNibFileImages=blobs),
    'unexpected sounds': lambda o: o[nib.data].update(NSNibFileSounds=blobs),
    'unexpected blobs': lambda o: o[blobs.data]['NS.objects'].append(payload),
    'truncated archive': lambda o: o.__setitem__(payload.data,nested[:-1]),
    'non-data archive': lambda o: o.__setitem__(payload.data,'bplist00'),
}
for desc,fn in {**nested_bad,**reusable_bad}.items():
    a=plistlib.loads(reusable); o=a['$objects']
    if desc in nested_bad:
        inner=plistlib.loads(nested); fn(inner['$objects'])
        o[payload.data]=plistlib.dumps(inner,fmt=plistlib.FMT_BINARY)
    else: fn(o)
    blob=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
    try: run(blob,False)
    except AssertionError as e: raise AssertionError(desc) from e
    if desc=='unsupported matching path' and len(sys.argv)>3: (Path(sys.argv[3])/'BadReusable.nib').write_bytes(blob)

# The editor also stores the same row under the column, with its own OIDs
# but no reuse identifier. Copy only its reachable subgraph into outer UIDs.
for source in (without_map,reusable):
    a=plistlib.loads(source); o=a['$objects']; inner=plistlib.loads(nested)['$objects']
    del inner[row.data]['NSReuseIdentifierKey']
    copied={U(0):U(0)}
    def copy_row(v):
        if isinstance(v,U):
            if v not in copied:
                copied[v]=add(None)
                o[copied[v].data]=copy_row(inner[v.data])
            return copied[v]
        if isinstance(v,list): return list(map(copy_row,v))
        if isinstance(v,dict): return {k:copy_row(w) for k,w in v.items()}
        return v

    views=copy_row([row,image,picture,label,caption])
    links=copy_row(inner[connections.data]['NS.objects'])
    o[318]['NS.objects'].extend(views)
    o[324]['NS.objects'].extend([column,copied[row],copied[image],copied[row],copied[label]])
    o[7]['NS.objects'].extend(links)
    for uid in views+links:
        o[325]['NS.objects'].append(uid); o[326]['NS.objects'].append(add(uid.data))
    prototype=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
    if source==without_map:
        run(prototype,False)
        continue
    private={uid.data for uid in views+links}
    q=run(prototype,True,private); assert (q.n,q.m)==(62,51)
    if len(sys.argv)>3: (Path(sys.argv[3])/'Prototype.nib').write_bytes(prototype)
    reverse_uids(a)
    run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),True,{len(o)-u for u in private})

prototype_bad = {
    'reversed prototype views': lambda o: o[copied[children].data]['NS.objects'].reverse(),
    'prototype binding options': lambda o: o[copied[text_link].data].update(NSOptions=U(0)),
    'wrong prototype owner': lambda o: o[324]['NS.objects'].__setitem__(-5,outline),
    'wrong prototype outlet': lambda o: o[copied[image_out].data].update(NSDestination=copied[label]),
    'wrong prototype binding': lambda o: o[copied[text_link].data].update(NSNibBindingConnectorVersion=1),
    'shared live control': lambda o: o[153]['NS.objects'].append(copied[image]),
    'malformed prototype child': lambda o: o[copied[label].data].update(NSSuperview=copied[image]),
}
for desc,fn in prototype_bad.items():
    a=plistlib.loads(prototype); fn(a['$objects'])
    try: run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),False)
    except AssertionError as e: raise AssertionError(desc) from e

# Sloth rows 585–593 and 654 on the original graph. Only the controller
# and the two reciprocal outlets have OIDs; the proxy stays private.
def add_tree():
    proxy_class=descriptor('_NSManagedProxy'); proxy=add({'$class':proxy_class})
    tree_class=descriptor('NSTreeController','NSObjectController','NSController')
    declared=collection(U(55),add('name'),add('image'),add('displayname'))
    children_key=add('children')
    tree=add({'$class':tree_class,'_NSManagedProxy':proxy,'NSDeclaredKeys':declared,
              'NSTreeContentChildrenKey':children_key,'NSSelectsInsertedObjects':True,
              'NSAvoidsEmptySelection':True,'NSPreservesSelection':True})
    o[318]['NS.objects'].append(tree); o[324]['NS.objects'].append(U(2))
    o[325]['NS.objects'].append(tree); o[326]['NS.objects'].append(add(tree.data))
    tree_out=U(scroll_outlet(U(9),tree,'treeController'))
    content_out=U(scroll_outlet(tree,U(9),'content'))
    return tree,tree_out,content_out,proxy_class,proxy,tree_class,declared,children_key

a=plistlib.loads(raw); o=a['$objects']
tree,tree_out,content_out,proxy_class,proxy,tree_class,declared,children_key=add_tree()
tree_blob=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
q=run(tree_blob,True); assert (q.n,q.m)==(55,53)
if len(sys.argv)>3: (Path(sys.argv[3])/'Tree.nib').write_bytes(tree_blob)
o[children_key.data]='subitems'
o[declared.data]['NS.objects'].reverse()
reverse_uids(a)
run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),True)

def shared_proxy(o):
    second=add(dict(o[tree.data],NSDeclaredKeys=collection(U(55),*o[declared.data]['NS.objects'])))
    o[318]['NS.objects'].append(second); o[324]['NS.objects'].append(U(2))
    o[325]['NS.objects'].append(second); o[326]['NS.objects'].append(add(second.data))

def live_binding(o):
    link=add({'$class':descriptor('NSNibBindingConnector','NSNibConnector'),'NSSource':tree,'NSDestination':U(9),
              'NSNibBindingConnectorVersion':2,'NSBinding':add('contentArray'),'NSKeyPath':o[content_out.data]['NSLabel'],
              'NSLabel':add('contentArray: content')})
    o[7]['NS.objects'].append(link)
    o[325]['NS.objects'].append(link); o[326]['NS.objects'].append(add(link.data))

tree_bad = {
    'wrong tree owner': lambda o: o[324]['NS.objects'].__setitem__(-1,U(9)),
    'wrong tree chain': lambda o: o[tree_class.data]['$classes'].remove('NSObjectController'),
    'wrong proxy chain': lambda o: o[proxy_class.data]['$classes'].insert(1,'NSController'),
    'nonempty proxy': lambda o: o[proxy.data].update(NSContent=U(9)),
    'missing proxy': lambda o: o[tree.data].pop('_NSManagedProxy'),
    'shared proxy': shared_proxy,
    'proxy destination': lambda o: o[tree_out.data].update(NSDestination=proxy),
    'proxy source': lambda o: o[content_out.data].update(NSSource=proxy),
    'wrong content outlet': lambda o: o.__setitem__(o[content_out.data]['NSLabel'].data,'items'),
    'content targets owner': lambda o: o[content_out.data].update(NSDestination=U(2)),
    'content targets view': lambda o: o[content_out.data].update(NSDestination=U(152)),
    'children key path': lambda o: o.__setitem__(children_key.data,'self.children'),
    'empty children key': lambda o: o.__setitem__(children_key.data,''),
    'short key list': lambda o: o[declared.data]['NS.objects'].pop(),
    'long key list': lambda o: o[declared.data]['NS.objects'].append(children_key),
    'duplicate key text': lambda o: o.__setitem__(o[declared.data]['NS.objects'][2].data,'name'),
    'declared key path': lambda o: o.__setitem__(o[declared.data]['NS.objects'][1].data,'self.image'),
    'declared selector': lambda o: o.__setitem__(o[declared.data]['NS.objects'][0].data,'name:'),
    'live tree binding': live_binding,
}
for flag in ('NSSelectsInsertedObjects','NSAvoidsEmptySelection','NSPreservesSelection'):
    tree_bad['false '+flag]=lambda o,k=flag: o[tree.data].__setitem__(k,False)
    tree_bad['missing '+flag]=lambda o,k=flag: o[tree.data].pop(k)
for desc,fn in tree_bad.items():
    a=plistlib.loads(tree_blob); o=a['$objects']; fn(o)
    try: run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),False)
    except AssertionError as e: raise AssertionError(desc) from e

def tree_binding(src,dst,name,path):
    uid=scroll_outlet(src,dst,name+': '+path)
    o[uid].update({'$class':connector,'NSNibBindingConnectorVersion':2,'NSBinding':add(name),'NSKeyPath':add(path)})
    return uid

for source in (raw,scrolled):
    a=plistlib.loads(source); o=a['$objects']
    tree=add_tree()[0]
    connector=descriptor('NSNibBindingConnector','NSNibConnector')
    sort=tree_binding(tree,U(9),'sortDescriptors','self.sortDescriptors')
    content=tree_binding(tree,U(9),'contentArray','content')
    if source==raw:
        model=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
        run(model,True)
        if len(sys.argv)>3: (Path(sys.argv[3])/'TreeModel.nib').write_bytes(model)

outline_out=scroll_outlet(U(9),outline,'outlineView')
run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),False)
arranged=tree_binding(outline,tree,'content','arrangedObjects')
bound=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
if len(sys.argv)>3: (Path(sys.argv[3])/'BoundTree.nib').write_bytes(bound)
for reverse in (False,True):
    if reverse:
        o[7]['NS.objects'].reverse()
        reverse_uids(a)
    q=run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),True)
    controller,=(x for x in q.objects[:q.n] if x.kind==25)
    expected=[9,outline.data,sort,content,arranged]
    assert list((c.c_ushort*5).from_buffer(controller.frame))==[len(o)-i if reverse else i for i in expected]
bad_bindings=((sort,'NSDestination',U(2)),(sort,'NSDestination',U(268)),(sort,'NSNibBindingConnectorVersion',1),
              (content,'NSKeyPath',o[sort]['NSKeyPath']),(content,'NSLabel',o[sort]['NSLabel']),
              (arranged,'NSSource',clip),(arranged,'NSDestination',U(9)),(outline_out,'NSDestination',clip))
for uid,field,value in bad_bindings:
    a=plistlib.loads(bound); a['$objects'][uid][field]=value
    run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),False)
a=plistlib.loads(bound); o=a['$objects']
tree_binding(tree,U(9),'contentArray','content')
run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),False)

# Both popup shapes on the Return graph. The cell owns the menu; the selected
# item is a reference into its ordered children, not a second ownership edge.
a=plistlib.loads(returned); o=a['$objects']
popup_class=add({'$classname':'NSPopUpButton','$classes':['NSPopUpButton',*o[192]['$classes']]})
cell_class=add({'$classname':'NSPopUpButtonCell','$classes':['NSPopUpButtonCell','NSMenuItemCell',*o[191]['$classes']]})
action=add('_popUpItemAction:')

def popup_object(parent, record):
    uid=add(record)
    o[318]['NS.objects'].append(uid); o[324]['NS.objects'].append(parent)
    o[325]['NS.objects'].append(uid); o[326]['NS.objects'].append(add(uid.data))
    return uid

for swapped in (True,False):
    control=dict(o[182],NSAllowsLogicalLayoutDirection=False,NSSubviews=add({'$class':U(55),'NS.objects':[]}),
                 NSFrame=add('{{20, 90}, {95, 22}}' if swapped else '{{130, 90}, {99, 22}}'))
    del control['NSHuggingPriority']
    control['$class']=popup_class
    view=popup_object(U(152),control)
    o[153]['NS.objects'].append(view)
    cell=dict(o[185],NSControlView=view,NSPreferredEdge=1,NSArrowPosition=2,NSAltersState=True,
              NSUsesItemFromMenu=True,NSMenuItemRespectAlignment=True,NSButtonFlags=109199360,
              NSCellFlags=71303232 if swapped else -2076180416,NSCellFlags2=133120)
    del cell['NSContents']
    cell['$class']=cell_class
    control['NSCell']=popup_object(view,cell)
    items=[]
    cell['NSMenu']=popup_object(control['NSCell'],dict(o[14],NSTitle=U(37),NSMenuItems=add({'$class':U(55),'NS.objects':items})))
    if swapped:
        cell.update(NSMenuItem=U(0),NSSelectedIndex=-1)
        empty_view,empty_cell,empty_menu=view,control['NSCell'],cell['NSMenu']
        continue
    for title in ('Any','','Read','Write','Read/Write'):
        item=dict(o[36],NSMenu=cell['NSMenu'],NSTarget=control['NSCell'],NSAction=action)
        if title:
            del item['NSIsSeparator'],item['NSIsDisabled']
            item.update(NSTitle=add(title),NSKeyEquivModMask=1048576)
        items.append(popup_object(cell['NSMenu'],item))
    cell['NSMenuItem']=items[3]
    o[items[3].data]['NSState']=1

# Start away from index zero so that choosing the first item cannot pass activation.
standard=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
run(standard,True)
if len(sys.argv)>3: (Path(sys.argv[3])/'StandardPopups.nib').write_bytes(standard)
# Sloth connects a populated popup to a separate submenu after decoding its cell.
outlet=add({'$class':U(12),'NSSource':view,'NSDestination':U(43),'NSLabel':add('menu')})
o[7]['NS.objects'].append(outlet)
o[325]['NS.objects'].append(outlet); o[326]['NS.objects'].append(add(outlet.data))
linked=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
q=run(linked,True); assert q.n==65 and q.m==57
if len(sys.argv)>3: (Path(sys.argv[3])/'PopupOutlet.nib').write_bytes(linked)
for change in (dict(NSLabel=U(11)),dict(NSDestination=items[0]),dict(NSDestination=empty_menu)):
    bad_link=plistlib.loads(linked)
    bad_link['$objects'][outlet.data].update(change)
    run(plistlib.dumps(bad_link,fmt=plistlib.FMT_BINARY),False)
a=plistlib.loads(standard); o=a['$objects']; cell=o[control['NSCell'].data]
swap_class=add({'$classname':'NSClassSwapper','$classes':['NSClassSwapper','NSObject']})
o[empty_view.data].update({'$class':swap_class,'NSClassName':add('VolumesPopUpButton'),'NSOriginalClassName':add('NSPopUpButton')})
swapped_popups=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
# The custom class and its tooltip must survive together in either UID order.
help_class=add({'$classname':'NSIBHelpConnector','$classes':['NSIBHelpConnector','NSObject']})
tip=add({'$class':help_class,'NSDestination':empty_view,'NSFile':add('NSToolTipHelpKey'),
         'NSMarker':add('Select volume')})
o[7]['NS.objects'].append(tip)
o[325]['NS.objects'].append(tip); o[326]['NS.objects'].append(add(tip.data))
cell['NSMenuItem']=items[0]
o[items[0].data]['NSState']=o[items[3].data].pop('NSState')
popups=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
q=run(popups,True); assert q.n==65 and q.m==56
if len(sys.argv)>3: (Path(sys.argv[3])/'Popups.nib').write_bytes(popups)
reverse_uids(a)
run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),True)

selected,separator,other=items[0].data,items[1].data,items[2].data
filled=control['NSCell'].data
popup_bad = {
    'wrong popup superclass': lambda o: o[popup_class.data]['$classes'].remove('NSButton'),
    'wrong popup cell chain': lambda o: o[cell_class.data]['$classes'].remove('NSMenuItemCell'),
    'wrong original class': lambda o: o.__setitem__(o[empty_view.data]['NSOriginalClassName'].data,'NSButton'),
    'invalid swapped class': lambda o: o.__setitem__(o[empty_view.data]['NSClassName'].data,'Bad Class'),
    'nested popup view': lambda o: o[control['NSSubviews'].data]['NS.objects'].append(empty_view),
    'shared popup cell': lambda o: o[view.data].update(NSCell=empty_cell),
    'wrong popup control': lambda o: o[filled].update(NSControlView=empty_view),
    'shared popup menu': lambda o: o[filled].update(NSMenu=empty_menu),
    'foreign item menu': lambda o: o[other].update(NSMenu=empty_menu),
    'empty popup selects foreign item': lambda o: o[empty_cell.data].update(NSMenuItem=items[0]),
    'foreign selection': lambda o: o[filled].update(NSMenuItem=U(36)),
    'selection disagrees with state': lambda o: o[filled].update(NSMenuItem=items[2]),
    'missing selected state': lambda o: o[selected].pop('NSState'),
    'invalid selected state': lambda o: o[selected].update(NSState=-1),
    'duplicate selected state': lambda o: o[other].update(NSState=1),
    'empty popup index': lambda o: o[empty_cell.data].update(NSSelectedIndex=0),
    'inconsistent popup index': lambda o: o[filled].update(NSSelectedIndex=2),
    'wrong popup action': lambda o: o.__setitem__(action.data,'submenuAction:'),
    'foreign cell target': lambda o: o[other].update(NSTarget=empty_cell),
    'separator missing action': lambda o: o[separator].pop('NSAction'),
    'wrong modifier mask': lambda o: o[other].update(NSKeyEquivModMask=1),
    'unknown popup button flags': lambda o: o[filled].update(NSButtonFlags=109199361),
    'unknown popup button flags 2': lambda o: o[filled].update(NSButtonFlags2=0),
    'unknown popup cell flags': lambda o: o[filled].update(NSCellFlags=-2076180415),
    'unknown popup cell flags 2': lambda o: o[empty_cell.data].update(NSCellFlags2=0),
    'popup ignores menu': lambda o: o[filled].update(NSUsesItemFromMenu=False),
}
for desc,fn in popup_bad.items():
    a=plistlib.loads(popups); fn(a['$objects'])
    try: run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),False)
    except AssertionError as e: raise AssertionError(desc) from e

# Sloth's custom popup has a delegate outlet. Keep Write selected in the
# separate stock popup so the connected SDK probe can change it to Read.
a=plistlib.loads(swapped_popups); o=a['$objects']
def popup_delegate():
    link=add({'$class':U(12),'NSSource':empty_view,'NSDestination':U(9),'NSLabel':U(11)})
    o[7]['NS.objects'].append(link)
    o[325]['NS.objects'].append(link); o[326]['NS.objects'].append(add(link.data))
    return link

delegate_link=popup_delegate()
delegated=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
for reverse in (False,True):
    if reverse: reverse_uids(a)
    blob=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
    q=run(blob,True); assert (q.n,q.m)==(65,57)
    link,source,target=[len(o)-u if reverse else u for u in (delegate_link.data,empty_view.data,9)]
    assert [(l.kind,l.source,l.destination,blob[l.label.off:l.label.off+l.label.len])
            for l in q.links[:q.m] if l.uid==link]==[(1,source,target,b'delegate')]
if len(sys.argv)>3: (Path(sys.argv[3])/'PopupDelegate.nib').write_bytes(delegated)

delegate_bad = {
    'popup delegate targets owner': lambda link: link.update(NSDestination=U(2)),
    'popup delegate targets view': lambda link: link.update(NSDestination=U(152)),
    'wrong popup delegate label': lambda link: link.update(NSLabel=add('dataSource')),
    'duplicate popup delegate': lambda link: popup_delegate(),
    'stock popup delegate': lambda link: link.update(NSSource=view),
}
for desc,fn in delegate_bad.items():
    a=plistlib.loads(delegated); o=a['$objects']; fn(o[delegate_link.data])
    try: run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),False)
    except AssertionError as e: raise AssertionError(desc) from e

# Sloth rows 69–74: synthesize only the ICC envelope, never the archived payload.
def gray_profile(size=4456, tags=5):
    data=bytearray(size)
    data[:4]=size.to_bytes(4,'big')
    data[12:24]=b'mntrGRAYXYZ '
    data[36:40]=b'acsp'
    data[128:132]=tags.to_bytes(4,'big')
    return bytes(data)

a=plistlib.loads(switches); o=a['$objects']; space=len(o); icc=space+1
o[167].update(NSWhite=b'1\0',NSComponents=b'1 1',NSCustomColorSpace=U(space))
o.extend([{'$class':U(space+3),'NSID':9,'NSModel':0,'NSICC':U(icc)},
          {'$class':U(space+2),'NS.data':gray_profile()},
          {'$classname':'NSMutableData','$classes':['NSMutableData','NSData','NSObject']},
          {'$classname':'NSColorSpace','$classes':['NSColorSpace','NSObject']}])
gray=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
assert run(gray,True).n==70
if len(sys.argv)>3: (Path(sys.argv[3])/'Gray.nib').write_bytes(gray)
reverse_uids(a)
run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),True)
for size,tags,width in ((132,0,1),(144,1,3),(65536,0,64)):
    a=plistlib.loads(gray); o=a['$objects']
    o[icc]['NS.data']=gray_profile(size,tags); o[167]['NSComponents']=b'1'*width
    run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),True)

gray_bad = {
    'space alone': lambda o: o[167].pop('NSComponents'),
    'components alone': lambda o: o[171].update(NSComponents=b'1 1'),
    'missing white': lambda o: o[167].pop('NSWhite'),
    'empty components': lambda o: o[167].update(NSComponents=b''),
    'long components': lambda o: o[167].update(NSComponents=b'1'*65),
    'text components': lambda o: o[167].update(NSComponents='1 1'),
    'catalog components': lambda o: o[164].update(NSComponents=b'1 1',NSCustomColorSpace=U(space)),
    'data as color space': lambda o: o[171].update(NSComponents=b'1 1',NSCustomColorSpace=U(icc)),
    'unsupported ID': lambda o: o[space].update(NSID=10),
    'wide ID': lambda o: o[space].update(NSID=(1<<32)+9),
    'unsupported model': lambda o: o[space].update(NSModel=1),
    'missing model': lambda o: o[space].pop('NSModel'),
    'wrong space chain': lambda o: o[space+3]['$classes'].insert(1,'NSColor'),
    'wrong data chain': lambda o: o[space+2]['$classes'].remove('NSData'),
    'immutable data': lambda o: o[space+2].update({'$classname':'NSData','$classes':['NSData','NSObject']}),
    'extra data field': lambda o: o[icc].update(NSLength=4456),
    'missing profile': lambda o: o[icc].pop('NS.data'),
    'text profile': lambda o: o[icc].update({'NS.data':'x'*132}),
}
profiles = {
    'short profile': (131).to_bytes(4,'big')+gray_profile(132,0)[4:-1],
    'oversize profile': gray_profile(65537),
    'short declared length': gray_profile()+b'\0',
    'long declared length': gray_profile()[:-1],
    'short tag table': gray_profile(143,1),
    'overflowing tag count': gray_profile(144,1<<30),
}
for offset in (12,16,23,36):
    data=bytearray(gray_profile()); data[offset]^=1
    profiles[f'ICC signature byte {offset}']=bytes(data)
for desc,data in profiles.items():
    gray_bad[desc]=lambda o,v=data: o[icc].update({'NS.data':v})
for desc,fn in gray_bad.items():
    a=plistlib.loads(gray); fn(a['$objects'])
    try: run(plistlib.dumps(a,fmt=plistlib.FMT_BINARY),False)
    except AssertionError as e: raise AssertionError(desc) from e

bad = {
    'missing parent': lambda o: o[324]['NS.objects'].pop(),
    'cycle': lambda o: o[324]['NS.objects'].__setitem__(2,U(9)),
    'duplicate ownership': lambda o: o[318]['NS.objects'].__setitem__(1,U(319)),
    'absent connector': lambda o: o[7]['NS.objects'].pop(),
    'duplicate connector': lambda o: o[7]['NS.objects'].__setitem__(1,U(8)),
    'duplicate OID': lambda o: o.__setitem__(430,1),
    'bad membership': lambda o: o[46]['NS.objects'].__setitem__(0,U(32)),
    'missing member': lambda o: o[19]['NS.objects'].pop(),
    'wrong submenu target': lambda o: o[38].update(NSTarget=U(14)),
    'missing inline action': lambda o: o[38].pop('NSAction'),
    'wrong parent': lambda o: o[193].update(NSSuperview=U(199)),
    'wrong cell': lambda o: o[182].update(NSCell=U(195)),
    'wrong content': lambda o: o[147].update(NSWindowView=U(199)),
    'window identifier points to view': lambda o: o[147].update(NSUserInterfaceItemIdentifier=U(152)),
    'inline autosave name': lambda o: o[147].update(NSFrameAutosaveName='Name'),
    'unsupported window style': lambda o: o[147].update(NSWindowStyleMask=31),
    'wide window style': lambda o: o[147].update(NSWindowStyleMask=(1<<32)+15),
    'integer titlebar flag': lambda o: o[147].update(NSTitlebarAppearsTransparent=1),
    'automatic tabbing': lambda o: o[147].update(NSWindowTabbingMode=0),
    'nonbuffered backing': lambda o: o[147].update(NSWindowBacking=0),
    'integer layer flag': lambda o: o[152].update(NSViewIsLayerTreeHost=1),
    'menu name points to menu': lambda o: o[14].update(NSName=U(14)),
    'unknown reachable descriptor': lambda o: o[192].update({'$classname':'NSPopUpButton'}),
    'unsupported well-formed required class': lambda o: o[192].update({
        '$classname':'NSPopUpButton','$classes':['NSPopUpButton','NSButton','NSControl','NSView','NSResponder','NSObject']}),
    'invalid superclass': lambda o: o[191]['$classes'].__setitem__(1,'NSUnknown'),
    'out-of-range UID': lambda o: o[267].update(NSDestination=U(9999)),
    'explicit null action target': lambda o: o[264].update(NSDestination=U(0)),
    'invalid menu checkmark': lambda o: o[32].update(NSState=2),
    'wide command mask': lambda o: o[32].update(NSKeyEquivModMask=(1<<32)+1048576),
    'missing button target': lambda o: o[309].pop('NSDestination'),
    'missing outlet target': lambda o: o[146].pop('NSDestination'),
    'inert action target': lambda o: o[267].update(NSDestination=U(205)),
    'two actions on button and cell': lambda o: o[309].update(NSSource=U(182)),
    'duplicate outlet': lambda o: o[222].update(NSLabel=o[146]['NSLabel']),
    'malformed action': lambda o: o.__setitem__(270,'not an action'),
    'unhandled required field': lambda o: o[182].update(NSBinding=U(9)),
    'visible content view': lambda o: o[5]['NS.objects'].append(U(152)),
    'duplicate visible window': lambda o: o[5]['NS.objects'].extend([U(147),U(147)]),
    'unsupported accessibility': lambda o: o[431]['NS.objects'].append(U(8)),
    'non-string drag type': lambda o: o[200]['NS.objects'].append(U(2)),
    'color cycle': lambda o: o[164].update(NSColor=U(164)),
    'unknown image resource type': lambda o: o[210].update(NSClassName=U(149)),
    'malformed frame': lambda o: o.__setitem__(155,'{{0,0},{2,-1}}'),
    'extra detached row': lambda o: o.append('detached'),
}
for desc, fn in bad.items():
    a=plistlib.loads(raw); fn(a['$objects']); b=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
    try: run(b,False)
    except AssertionError as e: raise AssertionError(desc) from e
    if desc=='wrong cell' and len(sys.argv)>3: (Path(sys.argv[3])/'Invalid.nib').write_bytes(b)
if len(sys.argv)>3: (Path(sys.argv[3])/'Permuted.nib').write_bytes(permuted)
print(f'PASS: all 54 identities, 50 connectors and inline action match plistlib through 1536 rows in both UID orders; Return, eight shared-source switches, search field, two separators, scroll hierarchy and outlets, outline column, tree bindings and two popups with custom delegate projected; reusable cell, editor prototype and custom gray metadata validated; {len(bad)+len(key_bad)+len(switch_bad)+len(search_bad)+len(box_bad)+len(scroll_bad)+scroll_refusals+len(column_bad)+len(nested_bad)+len(reusable_bad)+1+len(prototype_bad)+len(tree_bad)+len(bad_bindings)+1+len(popup_bad)+len(delegate_bad)+len(gray_bad)} malformed and 5 expanded refusals left output untouched')
