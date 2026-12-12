import os, select, subprocess, sys, time
from pathlib import Path

out = Path(sys.argv[1]); data = bytearray(); sent = False
mode = sys.argv[2]
present = mode in ('about','submenu')
command = 'darwinrun launch' + (' '+mode if present else '')
vm = subprocess.Popen(['qemu-system-x86_64','-cpu','Nehalem','-m','512M','-kernel',str(out/'guest.bin'),
    '-no-reboot','-display','none','-monitor','none','-serial','stdio'],
    stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
try:
    deadline=time.monotonic()+45
    while time.monotonic()<deadline and not data.endswith(b'halting on request\n'):
        if select.select([vm.stdout],[],[],.25)[0]:
            chunk=os.read(vm.stdout.fileno(),16384)
            if not chunk: break
            data.extend(chunk.replace(b'\r',b''))
        if not sent and b'space> ' in data:
            vm.stdin.write((command+'\nhalt\n').encode()); vm.stdin.flush(); sent=True
finally:
    vm.terminate(); vm.wait(timeout=10); (out/(mode+'.log' if present else 'serial.log')).write_bytes(data)
text=data.decode(errors='replace'); actual=text[text.find('space> darwinrun'):].splitlines()
print('\n'.join(actual))
result=['darwin: process exit 127']
if mode=='denied-menu': result.insert(0,'connected: denied direct ivar access')
binding=mode in ('binding','binding-options')
volume=mode in ('volume-popup','popup-delegate')
tree=mode in ('tree-binding','outline-binding')
if mode in ('connected','direct-menu','remapped','provider-links','nil-target','workspace-commands','lock','disclosure','window-delegate','initial-first-responder','menu-text','popups','popup-binding','popup-outlet','progress','defaults','scroll','column','scroll-menu','scroll-outlets') or binding or present or volume or tree:
    result=['connected: init','connected: window setter']
    if mode=='direct-menu': result+=['connected: awake verified direct NSMenu ivar and inherited access']
    if mode in ('scroll','column','scroll-menu','scroll-outlets','outline-binding'): result+=['connected: awake verified scroll frames, five ordered children, outline and header links']
    if mode in ('column','scroll-menu'): result+=['connected: awake verified column identity, lookup, title, widths and ascending name sort prototype']
    if mode=='scroll-outlets':
        result+=['connected: init','connected: init','connected: outline delegate and data source replaced and zeroed independently']
    if mode in ('scroll-menu','scroll-outlets'): result+=['connected: awake verified distinct header and outline menus, replacement and clearing']
    if mode in ('defaults','disclosure','popup-binding') or binding: result+=['connected: defaults setter']
    if mode=='popup-outlet': result+=['connected: awake verified shared submenu and replacement selection']
    if mode=='volume-popup': result+=['connected: awake verified empty popup and Any selection']
    if mode in ('popups','popup-binding','popup-delegate'): result+=['connected: awake verified empty popup and Write selection']
    if mode=='window-delegate':
        result+=['connected: init','connected: window delegate cleared on release and restored independently',
                 'connected: awake verified 25 outlets and 27 actions']
    elif mode=='initial-first-responder':
        result+=['connected: awake verified initial search responder, template ownership, restored delegate and silent setter, 27 outlets and 27 actions']
    elif mode=='progress':
        result+=['connected: progress setter','connected: awake verified progress frame, order, style, 25 outlets and 27 actions']
    elif tree:
        if mode=='outline-binding': result+=['connected: awake verified bound outline expansion, collapse, sorted rows and stale item refusal']
        result+=['connected: awake verified nested tree identity, replaced content and sorted by name length',
                 'connected: did restored source order through tree binding']
    elif mode in ('defaults','disclosure','popup-binding') or binding:
        if mode=='popup-binding': result+=['connected: archived Write left defaults unset, popup followed Any']
        if binding:
            result+=['connected: awake verified seeded switch, defaults and proxy updates, isolated click writeback',
                     'connected: awake verified Command-7, disabled menu ignored and isolated menu writeback']
        if mode=='binding-options': result+=['connected: Case Sensitive follows defaults without changing manual enablement']
        if mode=='disclosure':
            result+=['connected: awake verified shared defaults, 25 outlets and 28 actions',
                     'connected: menu activated disclosure through performClick:']
        else: result+=['connected: awake verified shared defaults, 25 outlets and 27 actions']
    elif mode=='popup-delegate': result+=['connected: awake verified 25 outlets and 27 actions']
    elif mode=='scroll-menu': result+=['connected: awake verified 26 outlets and 27 actions']
    elif mode=='scroll-outlets': result+=['connected: awake verified 28 outlets and 27 actions']
    elif mode=='workspace-commands':
        result+=['connected: awake verified Hide Others and Show All disabled and disconnected',
                 'connected: Hide Others and Show All ignored, Preferences delivered']
    elif mode=='nil-target':
        result+=['connected: awake verified 24 outlets and 28 actions',
                 'connected: nil-target arrangeInFront: returned NO and menu delivered nothing',
                 'connected: nil-target preferences ignored without delegate and delivered after restore']
    else: result+=['connected: awake verified 24 outlets and 27 actions']
    if volume: result+=['connected: VolumesPopUpButton decoded and awoke with original cell and menu']
    if mode=='menu-text': result+=['connected: verified UTF-8 menu titles and Backspace key equivalent']
    if mode=='popups' or volume: result+=['connected: popup sent Read and ignored separator']
    if mode=='popup-binding': result+=['connected: popup wrote Read before dispatch, separator preserved Read']
    if present: result+=['connected: dispatching unbacked presentation','darwin: process exit 127']
    else:
        result+=['connected: did dispatched app, updater and cell actions without presenting' if mode=='provider-links' else
            'connected: did dispatched menu, updater, submenu and cell actions',
            'connected: Quit reached termination','darwin: process exit 0']
if mode in ('basic','renumbered'):
    result=['launch: init','launch: awake','launch: will','launch: did','darwin: process exit 0']
if actual != ['space> '+command,*result,'space> halt','  halting on request']:
    sys.exit('unexpected main-nib transcript')
