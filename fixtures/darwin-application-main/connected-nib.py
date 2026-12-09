"""Generate SDK probe declarations and independently expected menu positions.
The connected run packages the original bytes, not the reserialized plist."""
import hashlib, plistlib, re, sys
from pathlib import Path

raw=Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(raw).hexdigest()=='05db1252c7787601fbeed032835166ca0a97731317f760587c3509e57efb1e5e'
mode=sys.argv[2]; a=plistlib.loads(raw); o=a['$objects']; uid=plistlib.UID
d=o[a['$top']['IB.objectdata'].data]
links=[o[u.data] for u in o[d['NSConnections'].data]['NS.objects']]
if mode in ('connected','provider-links'):
    sys.stdout.buffer.write(raw); sys.exit()
if mode=='header':
    props=[]; actions=[]; routes=[]
    for l in links:
        name=o[l['NSLabel'].data]; s=l['NSSource'].data; t=l['NSDestination'].data
        assert re.fullmatch(r'[A-Za-z][A-Za-z0-9]*:?',name)
        def position(item):
            menu=o[item]['NSMenu'].data
            assert menu in (14,43)
            return f"{'menu' if menu==14 else 'sub'}, {o[o[menu]['NSMenuItems'].data]['NS.objects'].index(uid(item))}"
        if s==9 and t not in (14,147): props.append(f'X({name}, {position(t)})')
        if name.endswith(':') and t==9: actions.append(f'X({name[:-1]})')
        if name.endswith(':') and 'NSMenu' in o[s]:
            target={9:'self',2:'NSApp',268:'updater'}[t]
            routes.append(f'X({name[:-1]}, {target}, {position(s)})')
    assert (len(props),len(actions),len(routes))==(20,22,24)
    for key,vals in [('OUTLETS',props),('ACTIONS',actions),('MENU_ROUTES',routes)]: print('#define '+key+'(X) '+' '.join(vals))
    sys.exit()
if mode=='bad-action': o[o[301]['NSLabel'].data]='badAction:'
elif mode=='missing-method': o[o[301]['NSLabel'].data]='checkForUpdates:'  # on the updater, not the target delegate
elif mode=='unknown-action': o[o[301]['NSLabel'].data]='noSuchArchiveAction:'
elif mode=='wrong-type': o[146]['NSDestination']=uid(14)
elif mode=='missing-class': o[o[268]['NSClassName'].data]='AbsentUpdater'
elif mode!='remapped': raise ValueError(mode)
def remap(v):
    if isinstance(v,uid): return uid(len(o)-v.data) if v.data else v
    if isinstance(v,list): return list(map(remap,v))
    if isinstance(v,dict): return {k:remap(x) for k,x in v.items()}
    return v
for k in ('NSObjectsKeys','NSObjectsValues','NSOidsKeys','NSOidsValues','NSConnections'):
    o[d[k].data]['NS.objects'].reverse()
a['$objects']=[o[0],*[remap(x) for x in reversed(o[1:])]]; a['$top']=remap(a['$top'])
plistlib.dump(a,sys.stdout.buffer,fmt=plistlib.FMT_BINARY)
