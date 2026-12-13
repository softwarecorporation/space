"""Generate SDK probe declarations and independently expected menu positions.
The connected run packages the original bytes, not the reserialized plist."""
import hashlib, plistlib, re, sys
from pathlib import Path

raw=Path(sys.argv[1]).read_bytes()
assert hashlib.sha256(raw).hexdigest()=='05db1252c7787601fbeed032835166ca0a97731317f760587c3509e57efb1e5e'
mode=sys.argv[2]
options=mode in ('binding-options','binding-options-true','binding-options-zero',
                 'binding-options-key','binding-options-duplicate')
menu_binding=options or mode in ('binding','duplicate-menu-binding','separator-binding','binding-mask')
binding=menu_binding or mode in ('duplicate-binding','binding-path','binding-label','binding-target','binding-push')
if binding: raw=Path(sys.argv[3]).read_bytes()  # check-reader.py's Switches.nib
initial=mode=='startup' or mode.endswith(('initial-first-responder','search-delegate','search-menu-template'))
if initial: raw=Path(sys.argv[3]).read_bytes()  # check-reader.py's Search.nib
scroll_menu=mode in ('scroll-menu','wrong-header-menu','wrong-outline-menu')
if scroll_menu: raw=Path(sys.argv[3]).read_bytes()  # check-reader.py's Column.nib
popup_binding=mode in ('popup-binding','popup-binding-view','popup-binding-label','duplicate-popup-binding')
popups=mode in ('popups','popup-startup') or popup_binding
if popups: raw=Path(sys.argv[3]).read_bytes()  # check-reader.py's StandardPopups.nib
a=plistlib.loads(raw); o=a['$objects']; uid=plistlib.UID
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
def add(value):
    o.append(value)
    return uid(len(o)-1)
if scroll_menu:
    # As in ScrollOutlets.nib, without the separate delegate/dataSource links.
    outline,=[uid(i) for i,x in enumerate(o) if isinstance(x,dict) and 'NSTableColumns' in x]
    header=o[outline.data]['NSHeaderView']
    assert o[header.data]['NSTableView']==outline
    for source,target,wrong in ((header,43,'wrong-header-menu'),(outline,14,'wrong-outline-menu')):
        link=add({'$class':uid(12),'NSSource':source,'NSLabel':add('menu'),
                  'NSDestination':uid(9 if mode==wrong else target)})
        o[7]['NS.objects'].append(link)
        o[325]['NS.objects'].append(link); o[326]['NS.objects'].append(add(link.data))
    sys.stdout.buffer.write(plistlib.dumps(a,fmt=plistlib.FMT_BINARY))
    sys.exit()
def tooltips(entries):
    help_class=add({'$classname':'NSIBHelpConnector','$classes':['NSIBHelpConnector','NSObject']})
    help_key=add('ExternalHelp' if mode=='bad-help' else 'NSToolTipHelpKey')
    for destination,marker in entries:
        link=add({'$class':help_class,'NSDestination':destination,'NSFile':help_key,'NSMarker':add(marker)})
        o[7]['NS.objects'].append(link)
        o[325]['NS.objects'].append(link); o[326]['NS.objects'].append(add(link.data))
def reorder(indices):
    positions={old:new for new,old in enumerate(indices)}
    def remap(v):
        if isinstance(v,uid): return uid(positions[v.data]) if v.data else v
        if isinstance(v,list): return list(map(remap,v))
        if isinstance(v,dict): return {k:remap(x) for k,x in v.items()}
        return v
    a['$objects']=[remap(o[i]) for i in indices]
    a['$top']=remap(a['$top'])
if mode in ('lock','bad-lock','bad-lock-state','bad-picker'):
    del o[157]['NSCharacterPickerEnabled']
    if mode=='bad-picker': o[157]['NSCharacterPickerEnabled']=1
    o[183]='{{309, 257}, {20, 20}}'
    o[186]['NS.string']=''
    del o[185]['NSAlternateImage']
    image='NSUnknownTemplate' if mode=='bad-lock' else 'NSLockLockedTemplate'
    o[185].update(NSNormalImage=add(dict(o[210],NSResourceName=add(image))),
                  NSButtonFlags=-2042609664,NSButtonFlags2=70,
                  NSCellFlags=-2080374720,NSCellFlags2=134219776)
    if mode=='bad-lock-state': o[185]['NSCellFlags'] ^= 64
    plistlib.dump(a,sys.stdout.buffer,fmt=plistlib.FMT_BINARY)
    sys.exit()
if mode in ('workspace-commands','wrong-workspace-commands'):
    items=o[o[14]['NSMenuItems'].data]['NS.objects']
    for index,title,selector in ((2,'Hide Others','hideOtherApplications:'),(4,'Show All','unhideAllApplications:')):
        entry=o[items[index].data]
        assert entry['NSIsSeparator'] and entry['NSIsDisabled']
        del entry['NSIsSeparator'],entry['NSIsDisabled']
        entry['NSTitle']=add(title)
        destination=9 if mode=='wrong-workspace-commands' and index==2 else 2
        ref=add({'$class':o[301]['$class'],'NSSource':items[index],
                 'NSDestination':uid(destination),'NSLabel':add(selector)})
        o[7]['NS.objects'].append(ref)
        o[325]['NS.objects'].append(ref); o[326]['NS.objects'].append(add(ref.data))
    plistlib.dump(a,sys.stdout.buffer,fmt=plistlib.FMT_BINARY)
    sys.exit()
if mode in ('nil-target','app-destination','null-destination','integer-destination'):
    items=o[o[14]['NSMenuItems'].data]['NS.objects']
    item=items[5]
    link,=[l for l in links if l['NSSource']==item]
    assert o[link['$class'].data]['$classname']=='NSNibControlConnector'
    assert o[link['NSLabel'].data]=='showPreferencesWindow:' and link['NSDestination']==uid(9)
    del link['NSDestination']
    if mode=='null-destination': link['NSDestination']=uid(0)
    if mode=='integer-destination': link['NSDestination']=9
    if mode in ('nil-target','app-destination'):
        entry=o[items[2].data]
        del entry['NSIsSeparator'],entry['NSIsDisabled']
        entry['NSTitle']=add('Bring All to Front')
        arrange=dict(link,NSSource=items[2],NSLabel=add('arrangeInFront:'))
        if mode=='app-destination': arrange['NSDestination']=uid(2)
        ref=add(arrange)
        o[7]['NS.objects'].append(ref)
        o[325]['NS.objects'].append(ref); o[326]['NS.objects'].append(add(ref.data))
    sys.stdout.buffer.write(plistlib.dumps(a,fmt=plistlib.FMT_BINARY))
    sys.exit()
if mode.startswith('menu-text'):
    # Keep the original action routes. Like Sloth, use direct NSString UIDs,
    # not Spectacle's localized wrappers or its shared empty key string.
    items=[o[u.data] for u in o[o[14]['NSMenuItems'].data]['NS.objects']]
    title='東京'
    key='\b'
    if mode=='menu-text-overlong': title='é'*128  # 128 UTF-16 units, 256 UTF-8 bytes
    elif mode=='menu-text-backspace': title='\b'
    elif mode=='menu-text-control': title='東\x01京'
    elif mode=='menu-text-key-control': key='\x07'
    elif mode not in ('menu-text','menu-text-surrogate'): raise ValueError(mode)
    # Replace each wrapper in place and drop its private localization rows.
    removed=set()
    for index,text in [(0,title),(1,'Check for Updates…'),(5,'Space 🚀')]:
        slot=items[index]['NSTitle'].data
        removed.update(o[slot][field].data for field in ('NSKey','NSDev'))
        o[slot]=text
    items[5]['NSKeyEquiv']=add(key)
    items[5]['NSKeyEquivModMask']=0x180000
    items[5]['NSState']=1
    items[1]['NSKeyEquivModMask']=0x120000
    reorder([i for i in range(len(o)) if i not in removed])
    data=plistlib.dumps(a,fmt=plistlib.FMT_BINARY)
    if mode=='menu-text-surrogate':
        # plistlib refuses unpaired surrogates. Replace only the low unit.
        pair='🚀'.encode('utf-16be')
        assert data.count(pair)==1
        data=data.replace(pair,pair[:2]+b'\x00X')
    sys.stdout.buffer.write(data)
    sys.exit()
if initial or mode.endswith('window-delegate'):
    if mode=='startup':
        o[d['NSVisibleWindows'].data]['NS.objects'].append(uid(147))
    if initial:
        children=o[153]['NS.objects']
        field=children[-1]
        view=o[field.data]
        assert o[view['$class'].data]['$classname']=='NSSearchField'
        # Search.nib's eight parser-only switches share the Preferences frame.
        source=o[o[children[5].data]['NSCell'].data]['NSAlternateImage']
        assert o[o[source.data]['NSImageName'].data]=='NSSwitch'
        del children[5:-1]
        for table in (318,324,325,326):
            del o[table]['NS.objects'][-18:-2]
        # Keep all 22 rows above the image (top 90) and left of the buttons.
        o[view['NSFrame'].data]='{{24, 273}, {151, 22}}'
        label='initialFirstResponder'
        destination={'wrong-initial-first-responder':uid(9),
                     'cell-initial-first-responder':view['NSCell']}.get(mode,field)
    else:
        label='delegate'
        destination=uid(268 if mode=='wrong-window-delegate' else 9)
    link={'$class':uid(12),'NSSource':uid(147),'NSLabel':add(label),'NSDestination':destination}
    outlets=[link]
    if initial:
        outlets.append({'$class':uid(12),'NSSource':field,'NSLabel':add('delegate'),
                        'NSDestination':uid(268 if mode=='wrong-search-delegate' else 9)})
        # The status menu belongs to File's Owner; its submenu belongs to item 38.
        template={'wrong-search-menu-template':uid(9),'submenu-search-menu-template':uid(43)}.get(mode,uid(14))
        outlets.append({'$class':uid(12),'NSSource':field,'NSLabel':add('searchMenuTemplate'),
                        'NSDestination':template})
    if mode.startswith('duplicate-'):
        index={'duplicate-search-delegate':1,'duplicate-search-menu-template':2}.get(mode,0)
        outlets.append(outlets[index].copy())
    for outlet in outlets:
        ref=add(outlet)
        o[7]['NS.objects'].append(ref)
        o[325]['NS.objects'].append(ref); o[326]['NS.objects'].append(add(ref.data))
    if initial:
        tooltips([(field,'Search Filter')])
        reorder([*range(source.data),*range(field.data,len(o))])
    plistlib.dump(a,sys.stdout.buffer,fmt=plistlib.FMT_BINARY)
    sys.exit()
if popups:
    empty,popup=o[153]['NS.objects'][5:]
    assert all(o[o[v.data]['$class'].data]['$classname']=='NSPopUpButton' for v in (empty,popup))
    tooltips([(empty,'No options'),(popup,'Access mode')])
    if mode=='popup-startup':
        o[d['NSVisibleWindows'].data]['NS.objects'].append(uid(147))
        # Keep both controls above the image and clear of Preferences and Quit.
        o[o[empty.data]['NSFrame'].data]='{{600, 273}, {95, 22}}'
        o[o[popup.data]['NSFrame'].data]='{{24, 273}, {151, 22}}'
        cell=o[o[popup.data]['NSCell'].data]
        o[cell['NSMenu'].data]['NSNoAutoenable']=True
    if not popup_binding:
        sys.stdout.buffer.write(plistlib.dumps(a,fmt=plistlib.FMT_BINARY))
        sys.exit()
if binding or popup_binding or mode in ('defaults','bad-defaults','duplicate-defaults') or mode.endswith('disclosure'):
    # Sloth MainMenu.nib UID 839, class record 840. Only the outlet is synthetic.
    cls=add({'$classname':'NSUserDefaultsController',
             '$classes':['NSUserDefaultsController','NSController','NSObject']})
    controller=add({'$class':cls,'NSSharedInstance':mode!='bad-defaults'})
    outlet=add({'$class':uid(12),'NSSource':uid(9),'NSDestination':controller,'NSLabel':add('defaultsController')})
    controllers=[controller]
    if mode=='duplicate-defaults': controllers.append(add(o[controller.data].copy()))
    for ref in controllers:
        o[318]['NS.objects'].append(ref); o[324]['NS.objects'].append(d['NSRoot'])
    connectors=[outlet]
    if popup_binding:
        # Sloth MainMenu.nib UID 838 binds the populated cell, not its control view.
        cls=add({'$classname':'NSNibBindingConnector',
                 '$classes':['NSNibBindingConnector','NSNibConnector','NSObject']})
        label='selectedValue: values.accessMode' if mode!='popup-binding-label' else 'selectedValue: values.otherMode'
        link={'$class':cls,'NSNibBindingConnectorVersion':2,'NSBinding':add('selectedValue'),
              'NSKeyPath':add('values.accessMode'),'NSLabel':add(label),
              'NSSource':popup if mode=='popup-binding-view' else o[popup.data]['NSCell'],
              'NSDestination':controller}
        connectors.append(add(link))
        if mode=='duplicate-popup-binding': connectors.append(add(link.copy()))
    if mode.endswith('disclosure'):
        o[183]='{{313, 283}, {13, 13}}'
        o[186]['NS.string']=''
        del o[185]['NSAlternateImage']
        o[185].update(NSButtonFlags=-1199030272,NSButtonFlags2=133,NSCellFlags=-2080374784,NSCellFlags2=0)
        if mode=='bad-disclosure': o[185]['NSButtonFlags2']=129
        o[302]='disclosureChanged:'
        # Like Sloth's View menu, send performClick: to the button, not its cell.
        item=o[o[14]['NSMenuItems'].data]['NS.objects'][2]
        entry=o[item.data]
        del entry['NSIsSeparator'],entry['NSIsDisabled']
        entry['NSTitle']=add('Toggle disclosure')
        connectors.append(add({'$class':o[301]['$class'],'NSSource':item,
                               'NSDestination':uid(185 if mode=='cell-disclosure' else 182),
                               'NSLabel':add('setTarget:' if mode=='setter-disclosure' else 'performClick:')}))
        cls=add({'$classname':'NSNibBindingConnector',
                 '$classes':['NSNibBindingConnector','NSNibConnector','NSObject']})
        connectors.append(add({'$class':cls,'NSNibBindingConnectorVersion':2,'NSBinding':add('value'),
                               'NSKeyPath':add('values.disclosure'),'NSLabel':add('value: values.disclosure'),
                               'NSSource':uid(182),'NSDestination':controller}))
    if binding:
        # Sloth MainMenu.nib UID 907. The archived switch starts off.
        switch=o[153]['NS.objects'][10]
        cell=o[o[switch.data]['NSCell'].data]
        assert o[cell['NSContents'].data]=='Applications Only' and cell['NSCellFlags']==67108864
        cls=add({'$classname':'NSNibBindingConnector',
                 '$classes':['NSNibBindingConnector','NSNibConnector','NSObject']})
        path='values.showApplicationsOnly' if mode!='binding-path' else 'values.showApplicationsOnly.extra'
        label='value: '+path if mode!='binding-label' else 'value: values.showDirectories'
        link={'$class':cls,'NSNibBindingConnectorVersion':2,'NSBinding':add('value'),
              'NSKeyPath':add(path),'NSLabel':add(label),
              'NSSource':uid(182) if mode=='binding-push' else switch,
              'NSDestination':uid(9) if mode=='binding-target' else controller}
        connectors.append(add(link))
        if mode=='duplicate-binding': connectors.append(add(link.copy()))
        if menu_binding:
            # Sloth UID 845. Reuse a separator slot to preserve all action positions.
            item=o[o[14]['NSMenuItems'].data]['NS.objects'][2]
            entry=o[item.data]
            assert entry['NSIsSeparator'] and entry['NSIsDisabled']
            if mode!='separator-binding':
                del entry['NSIsSeparator'],entry['NSIsDisabled']
                entry['NSTitle']=cell['NSContents']
                entry['NSKeyEquiv']=add('7')
                entry['NSKeyEquivModMask']=1048576 if mode!='binding-mask' else 1048577
            menu_link=dict(link,NSSource=item)
            connectors.append(add(menu_link))
            if mode=='duplicate-menu-binding': connectors.append(add(menu_link.copy()))
        if options:
            # Sloth connector 859, item 605 and options dictionary 862–865.
            item=o[o[14]['NSMenuItems'].data]['NS.objects'][4]
            entry=o[item.data]
            assert entry['NSIsSeparator'] and entry['NSIsDisabled']
            del entry['NSIsSeparator'],entry['NSIsDisabled']
            entry['NSTitle']=add('Case Sensitive')
            dictionary=add({'$classname':'NSDictionary','$classes':['NSDictionary','NSObject']})
            key='NSConditionallySetsEnabled' if mode!='binding-options-key' else 'NSConditionallySetsHidden'
            values=[add(0 if mode=='binding-options-zero' else mode=='binding-options-true')]
            if mode=='binding-options-duplicate': values.append(add(False))
            opts=add({'$class':dictionary,'NS.keys':[add(key)],'NS.objects':values})
            path='values.searchFilterCaseSensitive'
            connectors.append(add(dict(link,NSSource=item,NSOptions=opts,NSKeyPath=add(path),NSLabel=add('value: '+path))))
    o[7]['NS.objects'].extend(connectors)
    for ref in (*controllers,*connectors):
        o[325]['NS.objects'].append(ref); o[326]['NS.objects'].append(add(ref.data))
    sys.stdout.buffer.write(plistlib.dumps(a,fmt=plistlib.FMT_BINARY))
    sys.exit()
if mode in ('progress','bad-progress','bad-help','duplicate-help','duplicate-button-help','cell-button-help'):
    # Reuse the private maximum-size row for the shared window name.
    name=o[147].pop('NSWindowContentMaxSize')
    o[name.data]='ActivityWindow'
    o[147].update(NSUserInterfaceItemIdentifier=name,NSFrameAutosaveName=name,NSWindowStyleMask=15,
                  NSTitlebarAppearsTransparent=True,NSWindowTabbingMode=2,NSWindowIsRestorable=False)
    o[152]['NSViewIsLayerTreeHost']=True
    o[14]['NSName']=add('_NSMainMenu')
    o[14]['NSNoAutoenable']=True
    del o[154]['NSHuggingPriority']
    o[157]['NSTextColor']=add({'$class':uid(168),'NSColorSpace':1,'NSRGB':b'0.2411947514 0.2411947514 0.2411947514\0'})
    # Preserve the button's existing cell-to-delegate action route.
    o[182]['NSSubviews']=add({'$class':uid(55),'NS.objects':[]})
    o[186]['NS.string']='Refresh'
    del o[185]['NSAlternateImage']
    o[185].update(NSNormalImage=add(dict(o[210],NSResourceName=add('NSRefreshTemplate'))),
                  NSButtonFlags=-2034745312,NSButtonFlags2=1,NSKeyEquivalent=add('\r'))
    # Sloth MainMenu.nib UID 274 and outlet 577, reparented to the dialog.
    cls=add({'$classname':'NSProgressIndicator',
             '$classes':['NSProgressIndicator','NSView','NSResponder','NSObject']})
    view=add({'$class':cls,'NSFrame':add('{{697, 15}, {32, 32}}'),'NSpiFlags':28686,
              'NSHuggingPriority':add('{750, 750}'),'NSMaxValue':100.0,'NSNextResponder':uid(152),
              'NSViewIsLayerTreeHost':True,'NSSuperview':uid(152),'NSNibTouchBar':uid(0),'NSvFlags':289})
    outlet=add({'$class':uid(12),'NSSource':uid(9),'NSDestination':view,'NSLabel':add('progressIndicator')})
    o[153]['NS.objects'].append(view)  # Above the image, despite being owned first.
    o[318]['NS.objects'].insert(0,view); o[324]['NS.objects'].insert(0,uid(152))
    o[7]['NS.objects'].append(outlet)
    for ref in (view,outlet):
        o[325]['NS.objects'].append(ref); o[326]['NS.objects'].append(add(ref.data))
    home={'duplicate-help':20,'duplicate-button-help':182}.get(mode,32)
    button=185 if mode=='cell-button-help' else 182
    tooltips([(uid(20),'Applications'),(uid(home),'Home'),(uid(button),'Refresh list')])
    if mode=='bad-progress': o[view.data]['NSpiFlags'] ^= 1
    sys.stdout.buffer.write(plistlib.dumps(a,fmt=plistlib.FMT_BINARY))
    sys.exit()
if mode=='bad-action': o[o[301]['NSLabel'].data]='badAction:'
elif mode=='missing-method': o[o[301]['NSLabel'].data]='checkForUpdates:'  # on the updater, not the target delegate
elif mode=='unknown-action': o[o[301]['NSLabel'].data]='noSuchArchiveAction:'
elif mode=='wrong-type': o[146]['NSDestination']=uid(14)
elif mode=='missing-class': o[o[268]['NSClassName'].data]='AbsentUpdater'
elif mode!='remapped': raise ValueError(mode)
for k in ('NSObjectsKeys','NSObjectsValues','NSOidsKeys','NSOidsValues','NSConnections'):
    o[d[k].data]['NS.objects'].reverse()
reorder([0,*range(len(o)-1,0,-1)])
plistlib.dump(a,sys.stdout.buffer,fmt=plistlib.FMT_BINARY)
