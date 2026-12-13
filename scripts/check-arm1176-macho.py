#!/usr/bin/env python3
"""Run a compiled legacy ARM executable and inspect original Sudoku inside x86_64 Space."""
import argparse
import hashlib
from pathlib import Path
import plistlib
import re
import runpy
import shutil
import struct
import subprocess
import sys


def ordinary_launches(root, out, args, cases, common, boot):
    fixture = out / 'exit.macho'
    versioned = args.translator.read_bytes()
    assert versioned[:8] == b'SPARMv1\0'
    native = out / 'direct.macho'
    native.write_bytes(versioned[8:])
    result = lambda n: f'{common}\nARM interpreted _exit\ndarwin: process exit {n}'

    def check(label, selected, commands, translator=True, kernel=args.kernel, resources=(), helpers=()):
        image = out / (label + '.bin')
        cmd = [sys.executable, root/'scripts/pack-sci-image.py', kernel, image,
               f'20:{selected}', f'21:{args.libsystem}']
        if translator:
            cmd.append(f'45:{args.translator}')
        for resource in resources:
            cmd.extend(['--bundle-resource',resource])
        for helper in helpers:
            cmd.extend(['--bundle-helper',helper])
        subprocess.run(cmd, check=True)
        # Check the ordinary image really selects ARM, not a native runner
        # with a similarly named resource. Flat iPhone bundles use Info.plist.
        blob = image.read_bytes()
        table = struct.unpack_from('<Q', blob, 0xf00)[0] - 0x100000
        rows = [(kind, addr-0x100000, size) for kind, addr, size, _ in
                struct.iter_unpack('<4Q', blob[table+16:])]
        assert sorted(k for k, _, _ in rows) == [20,21,25]+([26] if resources or helpers else [])+([45] if translator else [])
        for kind, off, size in rows:
            if kind == 26:
                files = blob[off:off+size]
                for magic, names in ((b'SPBFILE1',resources),(b'SPBEXEC1',helpers)):
                    for name in names:
                        path = f'/Applications/{selected.name}/{name}'.encode() + b'\0'
                        data = (selected/name).read_bytes()
                        assert struct.pack('<8sII',magic,len(path),len(data)) + path + data in files
            if kind == 20:
                binary = selected
                if selected.is_dir():
                    binary = selected / plistlib.loads((selected/'Info.plist').read_bytes())['CFBundleExecutable']
                assert blob[off:off+size] == binary.read_bytes()
            if kind == 45:
                assert blob[off:off+size] == versioned
        boot(image, commands, out/(label+'.log'))
        return image

    image = check('ordinary-compiled', fixture, [
        ('darwinrun compiled', result(119)), ('darwinrun compiled arg', result(132)),
        # last byte of executable_path=/exit.macho, plus both argument initials
        ('darwinrun compiled A B', result(ord('o') + ord('A') + ord('B'))),
        ('darwinrun compiled' + ' x'*31, result((32*13 + ord('c') + 7) & 255)),
        ('darwinrun compiled' + ' x'*32, 'darwin: expected 1 to 32 arguments'),
        ('darwinrun compiled', result(119))])
    # Version checks at both boundaries, including an image changed after packaging.
    corrupt = bytearray(image.read_bytes())
    offset = corrupt.index(versioned)
    corrupt[offset+6] = ord('2')
    image = out / 'ordinary-version.bin'
    image.write_bytes(corrupt)
    boot(image, [('darwinrun compiled', 'darwin: unsupported ARM translator version')], out/'ordinary-version.log')
    invalid = out / 'v2.translator'
    invalid.write_bytes(corrupt[offset:offset+len(versioned)])
    wrong_cpu = out / 'arm.translator'
    wrong_cpu.write_bytes(versioned[:8] + fixture.read_bytes())
    for specs, message in [([invalid], 'expected SPARMv1'), ([wrong_cpu], 'expected SPARMv1'),
                           ([args.translator]*2, 'duplicate Darwin ARM translator')]:
        rc = subprocess.run([sys.executable, root/'scripts/pack-sci-image.py', args.kernel, out/'reject.bin',
                             *(f'45:{path}' for path in specs)], capture_output=True, text=True)
        assert rc.returncode and message in rc.stderr, rc.stderr
    check('ordinary-missing', fixture, [('darwinrun compiled', 'darwin: no packaged ARM translator')], False)
    # Grow only the read-only link-edit segment, leaving code and imports intact.
    large = out / 'large'
    payload = bytearray(fixture.read_bytes())
    link = payload.index(b'__LINKEDIT\0') - 8
    size = 98304 - struct.unpack_from('<I', payload, link+32)[0]
    struct.pack_into('<I', payload, link+28, size)
    struct.pack_into('<I', payload, link+36, size)
    large.write_bytes(payload.ljust(98304, b'\0'))
    check('ordinary-limit', large, [('darwinrun compiled', result(119))])
    oversize = out / 'oversize'
    oversize.write_bytes(large.read_bytes()+b'\0')
    check('ordinary-oversize', oversize, [('darwinrun oversize', 'ARM selected image unavailable\ndarwin: process exit 2')])
    check('ordinary-native', native, [('darwinrun direct', 'ARM selected image unavailable\ndarwin: process exit 2')])
    check('ordinary-static', root/'fixtures/darwin-armv6-exit.macho', [('darwinrun static', 'darwin: interpreted ARM exit 42')])
    client = out/'atoi.macho'
    entry = 0x1000+28+struct.unpack_from('<I',client.read_bytes(),20)[0]
    header = f'ARMv6 entry {entry:x} segments 4 dylibs 1 imports 5 indirect 6 relocations 0\n'
    # The client prints the full return and errno, initially 73. With no
    # arguments it parses all six C whitespace bytes followed by -00073!9.
    commands = []
    for arg, value, err in [('',-73,73), ('+00124tail',124,73), ('-15001',-15001,73),
                           ('word12',0,22), ('-',0,22), ('+-7',0,22), ('000',0,73),
                           ('0x21',0,73), ('0019',19,73), ('2147483647',2147483647,73),
                           ('-2147483648',-2147483648,73), ('2147483648',2147483647,34),
                           ('-2147483649000000000x',-2147483648,34), ('x edge',4,73)]:
        words = f'{value & 0xffffffff:08x} {err:08x}'
        commands.append((('darwinrun atoi '+arg).rstrip(),header+words+'\nARM interpreted _exit\ndarwin: process exit 0'))
    for arg in ('5 edge','x nil'):
        commands.append(('darwinrun atoi '+arg,header+'ARM memory denied\ndarwin: process exit 1'))
    check('ordinary-atoi',client,commands)
    client = out/'color.macho'
    entry = 0x1000+28+struct.unpack_from('<I',client.read_bytes(),20)[0]
    header = f'ARMv6 entry {entry:x} segments 4 dylibs 2 imports 12 indirect 12 relocations 0\n'
    check('ordinary-color',client,[('darwinrun color'+arg,header+f'ARM interpreted _exit\ndarwin: process exit {status}')
                                  for arg,status in [('',91),(' A B',93)]])
    if args.iphone_sdk:
        client = out/'pipe.macho'
        entry = 0x1000+28+struct.unpack_from('<I',client.read_bytes(),20)[0]
        header = f'ARMv6 entry {entry:x} segments 4 dylibs 1 imports 19 indirect 19 relocations 0\n'
        complete = ('darwinrun pipe',header+'ARM interpreted _exit\ndarwin: process exit 0')
        check('ordinary-pipe',client,[complete,('darwinrun pipe R',header+'ARM memory denied\ndarwin: process exit 1'),complete])
        app=out/'Exec.app'
        app.mkdir(exist_ok=True)
        (app/'Info.plist').write_bytes(plistlib.dumps({'CFBundleExecutable':'pipe'}))
        shutil.copyfile(client,app/'pipe')
        subprocess.run(['clang-19','-target','armv6-none-eabi','-c',root/'fixtures/arm1176-runner/exec-child.S','-o',out/'child.o'],check=True)
        subprocess.run(['ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary',out/'child.o','-o',app/'child'],check=True)
        shutil.copyfile(app/'child',app/'unselected')
        (app/'bad').write_bytes(b'not a Mach-O')
        (app/'unknown').write_bytes((app/'child').read_bytes().replace(b'_write',b'_other'))
        oversized=bytearray((app/'child').read_bytes())
        # Each extent fits separately, but both plus the file exceed 16 KiB.
        struct.pack_into('<I',oversized,oversized.index(b'__common')+36,4096)
        (app/'oversized').write_bytes(oversized)
        shutil.copyfile(app/'child',app/'data')
        direct='darwinrun pipe /Applications/Exec.app/child /Applications/Exec.app/unselected /Applications/Exec.app/bad '
        check('ordinary-exec',app,[(direct+'empty',complete[1]),(direct+'X=1',complete[1]),
                    ('darwinrun pipe child unselected bad',complete[1]),
                    ('darwinrun pipe child data bad',complete[1]),
                    (direct.replace('/unselected','/data')+'empty',complete[1]),
                    ('darwinrun pipe child unselected oversized',complete[1]),
                    ('darwinrun pipe /Applications/Exec.app/child /bin/sh unknown',complete[1]),
                    ('darwinrun pipe child Budget bad',header+'ARM budget exhausted\ndarwin: process exit 1'),
                    ('darwinrun pipe child ../child bad',complete[1])],
              resources=('data',),helpers=('child','bad','unknown','oversized'))
        shell=app/'Guest/bin/sh'
        shell.parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(out/'sh',shell)
        shutil.copyfile(shell,app/'decoy')
        invoke='darwinrun pipe /bin/sh sh /bin/login '
        check('shell-unselected',app,[(invoke+'missing none',complete[1])],resources=('decoy',))
        check('shell-resource',app,[(invoke+'missing none',complete[1]),
                                    ('darwinrun pipe child decoy bad',complete[1])],
              resources=('Guest/bin/sh','decoy'),helpers=('child','bad'))
        image=check('shell-selected',app,[(invoke+'ok '+word,complete[1]) for word in ('fish','1234')],
                    helpers=('Guest/bin/sh',))
        # An unknown role must invalidate the record before the parent starts.
        damaged=out/'shell-invalid-role.bin'
        payload=image.read_bytes()
        marker=b'SPBEXEC1'+struct.pack('<I',len(b'/Applications/Exec.app/Guest/bin/sh\0'))
        assert payload.count(marker)==1
        damaged.write_bytes(payload.replace(marker,b'SPBEXEC2'+marker[8:]))
        boot(damaged,[(invoke+'missing none','darwin: invalid bundle resource')],out/'shell-invalid-role.log')
        conflict=subprocess.run([sys.executable,root/'scripts/pack-sci-image.py',args.kernel,out/'reject.bin',
                                 f'20:{app}','--bundle-resource','child','--bundle-helper','child'],
                                capture_output=True,text=True)
        assert conflict.returncode and 'duplicate bundle resource path' in conflict.stderr, conflict.stderr
        shutil.copyfile(app/'unknown',shell)
        check('shell-refused',app,[(invoke+'bad none',complete[1])],helpers=('Guest/bin/sh',))
        client = out/'rune.macho'
        rune = client.read_bytes()
        entry = 0x1000+28+struct.unpack_from('<I',rune,20)[0]
        header = f'ARMv6 entry {entry:x} segments 4 dylibs 2 imports 4 indirect 4 relocations 1\n'
        commands = [('darwinrun rune'+arg, header+f'ARM interpreted _exit\ndarwin: process exit {status}')
                    for arg,status in [('',97),(' 7',7),(' Z',122)]]
        check('ordinary-rune',client,commands + [('darwinrun rune '+arg,header+'ARM memory denied\ndarwin: process exit 1')
              for arg in ('!w','!x','!b')] + commands[:1])
        for name,off,word,detail in [
                ('ordinal',8192+12+4,0x02000001,'3/5 references; first unsupported 2004 __DefaultRuneLocale from /usr/lib/libobjc.A.dylib'),
                ('outside',4112,3156,'4/5 references; first unsupported 2010 __DefaultRuneLocale from /usr/lib/libSystem.B.dylib'),
                ('lazy',rune.index(b'__nl_symbol_ptr')+56,7,'4/5 references; first unsupported 2004 __DefaultRuneLocale from /usr/lib/libSystem.B.dylib')]:
            changed = bytearray(rune)
            struct.pack_into('<I',changed,off,word)
            bad = out/f'rune-{name}.macho'; bad.write_bytes(changed)
            check('ordinary-rune-'+name,bad,[('darwinrun rune',header+'ARM resolved '+detail+
                  '\nARM unsupported dynamic bindings; no entry\ndarwin: process exit 2')])
    for label, _, expected in cases:
        if label == 'point-client':
            check('ordinary-point',out/'point.macho', [('darwinrun point',expected),
                  ('darwinrun point A B',expected.replace('process exit 91','process exit 93'))])
            wrong = out/'atoi-ordinal.macho'
            wrong.write_bytes((out/'point.macho').read_bytes().replace(b'_CGRectContainsPoint',b'_atoi'.ljust(20,b'\0')))
            check('ordinary-atoi-ordinal',wrong,[('darwinrun wrong',expected.split('\n')[0]+'\nARM resolved 2/3 references; '
                  'first unsupported 2004 _atoi from /System/Library/Frameworks/CoreGraphics.framework/CoreGraphics\n'
                  'ARM unsupported dynamic bindings; no entry\ndarwin: process exit 2')])
        if label == 'mach-page':
            fault = expected.split('\n')[0]+'\nARM memory denied\ndarwin: process exit 1'
            check('ordinary-'+label, out/(label+'.macho'), [('darwinrun pages',expected),
                  ('darwinrun pages A Z',expected.replace('exit 71','exit 73')),
                  ('darwinrun pages beyond',fault), ('darwinrun pages readonly',fault), ('darwinrun pages',expected)])
        if label == 'mach-hook':
            check('ordinary-'+label, out/(label+'.macho'), [('darwinrun hook',expected)])
        if label in ('crt-common','crt-historical','common-pointer'):
            prefix = expected.rsplit(' ',1)[0]
            fault = expected.split('\n')[0]+'\nARM memory denied\ndarwin: process exit 1'
            check('ordinary-'+label, out/(label+'.macho'), [
                ('darwinrun crt',expected), ('darwinrun crt A Z',f'{prefix} 143'),
                ('darwinrun crt nx',fault), ('darwinrun crt padding',fault), ('darwinrun crt',expected)])
        if label in ('termination', 'termination-thumb'):
            prefix = expected.rsplit(' ',1)[0]
            check('ordinary-'+label, out/(label+'.macho'), [
                ('darwinrun term'+arg, f'{prefix} {status}') for arg, status in
                [('',231), (' explicit',232), (' raw',73), (' preserve',41), (' quiet-exit',58),
                 (' skip-full',77), (' full',76), ('',231)]
            ] + [('darwinrun term output', expected.split('\n')[0]+'\né\nARM interpreted _exit\ndarwin: process exit 81'),
                 ('darwinrun term nx', expected.split('\n')[0]+'\nARM memory denied\ndarwin: process exit 1')])
            if args.no_serial_kernel:
                check('no-serial-'+label, out/(label+'.macho'), [('darwinrun term output', 'darwin: process exit 82')],
                      kernel=args.no_serial_kernel)
        if label in ('live-frame', 'live-bare'):
            status = 91 if label == 'live-frame' else 61
            prefix = expected.rsplit(' ',1)[0]
            check('ordinary-'+label, out/(label+'.macho'), [
                ('darwinrun live', expected), ('darwinrun live argument', f'{prefix} {status+1}'),
                ('darwinrun live', expected)])
        if label in ('ordinal-client','super-client','stret-client','super-stret-client'):
            selected = out/(label.removesuffix('-client')+'.macho')
            initial, with_args = (40,56) if label == 'ordinal-client' else (42,62)
            check('ordinary-'+label, selected, [('darwinrun ordinal', expected),
                  ('darwinrun ordinal A B', expected.replace(f'process exit {initial}',f'process exit {with_args}')),
                  ('darwinrun ordinal', expected)])
        if label in ('missing-import', 'entry-in-header', 'misbound-ordinal', 'Sudoku'):
            selected = args.sudoku.parent if label == 'Sudoku' else out/'Arm.app/Contents/Resources'/label
            check('ordinary-'+label, selected, [(f'darwinrun {label}', expected)]*2)
    if args.chess:
        chess=(args.chess/'Chess').read_bytes()
        assert hashlib.sha256(chess).hexdigest() == '1fd9899cd022ef72ea9f07f860099762a9f1bf1a9492cae7cc890408e5697ecd'
        header='ARMv6 entry 1d50 segments 6 dylibs 11 imports 64 indirect 74 relocations 155\n'
        def startup(pid, error, move, select, board, failure):
            return (header+'Creating board...\nCreating controller...\nLaunching chess engine...\n'
                    f'Reading gnuchess pid from {pid}\nmaking pipes...\nforking...\n'
                    f'/Applications/Chess.app/gnuchess: {error}\nChild process id: 2\ngnuchess started\n'
                    f'Loading audio file: {move}\nLoading audio file: {select}\n'
                    'starting engine thread\nengineThread started\nWaiting for move (0) from gnuchess...\n'
                    'Closing fds\nWaiting for gnuchess (2) to shutdown...\n'
                    'Waiting for move (0) from gnuchess...\nCreated ChessView\n'
                    'Checking saved boards...\n'
                    f'Loaded array from {board}. Has 0 items\nNo moves in file: {board}\n'
                    f'>>>>>>>>> newGame\n{failure}\ndarwin: process exit 1')
        launch='darwinrun --display-info --work-surface Chess'
        check('ordinary-chess',args.chess,[
            ('darwinrun Chess',header+'ARM display metadata denied\ndarwin: process exit 1'),
            (launch,startup('(null)','File does not exist','(null)','(null)','(null)','ARM memory denied'))]*2)
        bundle='/Applications/Chess.app/'
        assert hashlib.sha256((args.chess/'gnuchess').read_bytes()).hexdigest()=='a214648b431d6cabff866fec875736577c96f5c17c79163d1fc138cac9dcff84'
        check('ordinary-chess-resources',args.chess,[(launch,startup(bundle+'gnuchess.pid','Permission denied',
              bundle+'move.wav',bundle+'select.wav',bundle+'board.plist','ARM memory denied'))]*2,
              resources=('gnuchess','gnuchess.pid','move.wav','select.wav','pieceglow.png','board.plist'))
        # Keep malformed controls separate from the original bundle. The static
        # argv vector must never point to code; the cells must fit before rect.
        cells=chess.index(b'[8[8@"ChessCell"]]')
        assert struct.unpack_from('<4I',chess,0xa740)==(0xa9c0,0xa9cc,0,0)
        for label,offset,value,reason in [
                ('code-vector',0xa740,struct.pack('<I',0x1d50),'ARM unsupported image profile; no entry'),
                ('array-overlap',cells+1,b'9','ARM unsupported ObjC1 class graph; no entry')]:
            altered=bytearray(chess); altered[offset:offset+len(value)]=value
            path=out/(label+'.macho'); path.write_bytes(altered)
            check(label,path,[('darwinrun Chess',header+reason+'\ndarwin: process exit 2')])
    if args.mobiletextedit:
        editor=(args.mobiletextedit/'TextEdit').read_bytes()
        assert hashlib.sha256(editor).hexdigest()=='9650ae05db803fab37b6b76ac6a63d8188cd11f420588ba9a3381418635789b8'
        header='ARMv6 entry 1cd0 segments 6 dylibs 8 imports 26 indirect 21 relocations 22\n'
        selected=out/'TextEdit.app'
        selected.mkdir(exist_ok=True)
        for name in ('Info.plist','TextEdit'):
            shutil.copyfile(args.mobiletextedit/name,selected/name)
        (selected/'note').write_bytes(b'read me')
        (selected/'omitted').write_bytes(b'unselected')
        (selected/'large').write_bytes(b'a'*256)
        refused=[('darwinrun --scratch-copy TextEdit '+name,'ARM scratch copy unavailable\ndarwin: process exit 2')
                 for name in ('omitted','../note','/tmp/note','large')]
        image=check('mobiletextedit',selected,refused+[('darwinrun --display-info --work-surface TextEdit',
                    header+'ARM focused application event source unavailable\ndarwin: process exit 1')],resources=('note','large'))
        subprocess.run([sys.executable,root/'fixtures/arm1176-runner/check-focused-input.py',image,out,'--textedit'],check=True)
    if args.mobiletextedit_020:
        editor=(args.mobiletextedit_020/'TextEdit').read_bytes()
        assert hashlib.sha256(editor).hexdigest()=='bf882d6e6a094c326f1afb6fc51027cdee0d8a80af92ebc92c034d4cb41e658a'
        header='ARMv6 entry 2090 segments 6 dylibs 7 imports 30 indirect 21 relocations 33\n'
        image=check('mobiletextedit-020',args.mobiletextedit_020,[('darwinrun --display-info --work-surface TextEdit',
                    header+'ARM focused application event source unavailable\ndarwin: process exit 1')])
        work=out/'editor-020'; work.mkdir(exist_ok=True)
        subprocess.run([sys.executable,root/'fixtures/arm1176-runner/check-focused-input.py',image,work,'--textedit-020'],check=True)

    for bundle,version,entry,digest in [
        (args.mobiletextedit_030,'030','2560','69111b416deb786733f11684fcc309a24c9e4a5db93421eccb399efb032f3c71'),
        (args.mobiletextedit_031,'031','2370','50951842931c914e063537fdaeaf59da6df61b70ec89ab657c964127dc69ec0e')]:
        if not bundle: continue
        editor=(bundle/'TextEdit').read_bytes()
        assert hashlib.sha256(editor).hexdigest()==digest
        header=f'ARMv6 entry {entry} segments 6 dylibs 9 imports 42 indirect 25 relocations 59\n'
        label='mobiletextedit-'+version
        image=check(label,bundle,[('darwinrun --display-info --work-surface TextEdit',
                    header+'ARM focused application event source unavailable\ndarwin: process exit 1')],
                    resources=('FindInFinderButton.png','FindInFinderButtonPressed.png'))
        work=out/('editor-'+version); work.mkdir(exist_ok=True)
        subprocess.run([sys.executable,root/'fixtures/arm1176-runner/check-focused-input.py',image,work,'--textedit-'+version],check=True)
        # Seven padded class pairs have the byte length of nine packed pairs.
        for name,offset,value in [('class-gap',0x7950,1),('meta-gap',0x7790,1),('mode-overlap',0x7444,32)]:
            changed=bytearray(editor)
            struct.pack_into('<I',changed,offset,value)
            exe=out/(label+'-'+name+'.macho'); exe.write_bytes(changed)
            check(label+'-'+name,exe,[('darwinrun control',header+'ARM unsupported ObjC1 class graph; no entry\ndarwin: process exit 2')])

    def check_terminal(bundle, label, resources, startup, option):
        work=out/label
        selected=work/'Terminal.app'
        (selected/'Guest/bin').mkdir(parents=True,exist_ok=True)
        for name in ('Info.plist','Terminal',*resources):
            shutil.copyfile(bundle/name,selected/name)
        shutil.copyfile(out/'sh',selected/'Guest/bin/sh')
        resumed=startup+'Child process: 2\nmaster fd: 7\nARM focused application event source unavailable\ndarwin: process exit 1'
        image=check(label,selected,[('darwinrun --display-info --work-surface Terminal',resumed)],
                    resources=resources,helpers=('Guest/bin/sh',))
        subprocess.run([sys.executable,root/'fixtures/arm1176-runner/check-focused-input.py',image,work,option],check=True)

    if args.mobileterminal_v19:
        terminal=(args.mobileterminal_v19/'Terminal').read_bytes()
        assert hashlib.sha256(terminal).hexdigest()=='f6b300ce378eaa247da3d59e4114e64e95b418763a45b7b6b61e8cfa2b271fe0'
        header='ARMv6 entry 1f30 segments 6 dylibs 8 imports 30 indirect 41 relocations 19\n'
        check_terminal(args.mobileterminal_v19,'mobileterminal-v19',(),header,'--terminal-v19')
        for label,offset in [('meta',0x3170),('class',0x31f0)]:
            changed=bytearray(terminal)
            changed[offset]=1
            exe=out/('v19-'+label+'.macho'); exe.write_bytes(changed)
            check('v19-padding-'+label,exe,[('darwinrun control',header+'ARM unsupported ObjC1 class graph; no entry\ndarwin: process exit 2')])
    if args.mobileterminal_r53:
        terminal=(args.mobileterminal_r53/'Terminal').read_bytes()
        assert hashlib.sha256(terminal).hexdigest()=='7155a924ce543732d7f4e5e66ae5d3f22a4af41b87a1edb69803fa4d982fa8cb'
        header='ARMv6 entry 28a0 segments 6 dylibs 9 imports 36 indirect 46 relocations 17\n'
        check_terminal(args.mobileterminal_r53,'mobileterminal-r53',(),header+'Created ShellView\n','--terminal-r53')
    if args.mobileterminal_r54:
        terminal=(args.mobileterminal_r54/'Terminal').read_bytes()
        assert hashlib.sha256(terminal).hexdigest()=='0cf0234e657e676472a3c04fb99c85921fe2711b0e791e2011d0812d3bf250c5'
        header='ARMv6 entry 2810 segments 6 dylibs 9 imports 36 indirect 46 relocations 16\n'
        check_terminal(args.mobileterminal_r54,'mobileterminal-r54',(),header+'Created ShellView\n','--terminal-r54')
        fp=terminal.index(b'libarmfp.dylib\0')
        system=terminal.index(b'/usr/lib/libSystem.B.dylib\0')
        for label,offset,value,error in [
            ('armfp',fp-12,0,'ARM resolved 60/60 references; required library unavailable: libarmfp.dylib; no entry'),
            ('stderr',system-8,95<<16,'ARM resolved 59/60 references; first unsupported 40a0 ___stderrp from /usr/lib/libSystem.B.dylib\nARM unsupported dynamic bindings; no entry')]:
            changed=bytearray(terminal)
            struct.pack_into('<I',changed,offset,value)
            exe=out/('r54-'+label+'.macho'); exe.write_bytes(changed)
            check('r54-'+label,exe,[('darwinrun control',header+error+'\ndarwin: process exit 2')])
    if args.mobileterminal_v69:
        terminal=(args.mobileterminal_v69/'Terminal').read_bytes()
        assert hashlib.sha256(terminal).hexdigest()=='7b0175ee59f9ac611bc2df8ad0b3852b2bb38ffb208b8779b43d134b706dd2fe'
        # mov r3,#19 and mov r3,#50 before forkpty at 0x3400.
        assert struct.unpack_from('<3I',terminal,0x23cc)==(0xe3a03013,0xe1cd32bc,0xe3a03032)
        header='ARMv6 entry 1ef0 segments 6 dylibs 9 imports 38 indirect 48 relocations 16\n'
        check_terminal(args.mobileterminal_v69,'mobileterminal-v69',('Default.png',),header,'--terminal-v69')
    if args.mobileterminal_r73:
        terminal=(args.mobileterminal_r73/'Terminal').read_bytes()
        assert hashlib.sha256(terminal).hexdigest()=='6a62034a4128a81cb5e010f893a2fd3349a24e42f45bbc3d9db2bc40843e0121'
        # mov r3,#15 and mov r3,#41 before forkpty at 0x33b8.
        assert struct.unpack_from('<3I',terminal,0x2384)==(0xe3a0300f,0xe1cd32bc,0xe3a03029)
        fp=terminal.index(b'libarmfp.dylib\0')
        assert struct.unpack_from('<6I',terminal,fp-24)==(12,40,24,1185821113,0,0)
        # No undefined nlist (84..122) names library ordinal 9.
        assert 9 not in terminal[0x5000+84*12+7:0x5000+123*12:12]
        header='ARMv6 entry 1eb0 segments 6 dylibs 9 imports 39 indirect 48 relocations 17\n'
        check_terminal(args.mobileterminal_r73,'mobileterminal-r73',('Default.png',),header,'--terminal-r73')
        changed=bytearray(terminal)
        struct.pack_into('<I',changed,fp-12,1185821114)
        exe=out/'r73-armfp.macho'; exe.write_bytes(changed)
        check('r73-armfp',exe,[('darwinrun control',header+
              'ARM resolved 63/63 references; required library unavailable: libarmfp.dylib; no entry\ndarwin: process exit 2')])
    if args.mobileterminal:
        terminal=(args.mobileterminal/'Terminal').read_bytes()
        assert hashlib.sha256(terminal).hexdigest() == '34e91d5e4412cb96cd6bf5eafd149315ffeb8ed8f31808a3a73dd46ca8cb14ba'
        # v85 __OBJC file offsets are VA-0x2000; __TEXT strings are VA-0x1000.
        def literal(va): return terminal[va-0x1000:].split(b'\0',1)[0]
        # Both keyboard paths use a fresh animator, not +sharedAnimator.
        for pool in (0x1694,0x1a54):
            cells=struct.unpack_from('<8I',terminal,pool)
            assert [literal(struct.unpack_from('<I',terminal,cell-0x2000)[0]) for cell in cells]==[
                b'UITransformAnimation',b'alloc',b'initWithTarget:',b'setStartTransform:',b'setEndTransform:',
                b'UIAnimator',b'init',b'addAnimation:withDuration:start:']
        # Two file-backed images, two views (init and initWithFrame:), then
        # the setImage: sends at 0x3064 and 0x3078 share one selector cell.
        cells=struct.unpack_from('<6I',terminal,0x2570)
        assert [literal(struct.unpack_from('<I',terminal,cell-0x2000)[0]) for cell in cells]==[
            b'UIImage',b'initWithContentsOfFile:',b'UIImageView',b'init',b'initWithFrame:',b'setImage:']
        _,parent,child,_,_,size,ivars,methods=struct.unpack_from('<8I',terminal,0x43c0)
        assert (literal(child),literal(parent),size,ivars,methods)==(b'ShellKeyboard',b'UIKeyboard',40,0x6440,0x61c0)
        count,key,encoding,offset=struct.unpack_from('<4I',terminal,0x4440)
        assert (count,literal(key),literal(encoding),offset)==(1,b'_kbOut',b'B',36)
        # Literal pool for the launcher's class load, allocation, initialization and wiring.
        cells=[struct.unpack_from('<I',terminal,va-0x1000)[0] for va in (0x35f8,0x3534,0x3580,0x35fc,0x3600,0x3604)]
        assert [literal(struct.unpack_from('<I',terminal,cell-0x2000)[0]) for cell in cells]==[
            b'ShellKeyboard',b'alloc',b'initWithFrame:',b'setKeyboard:',b'setTapDelegate:',b'startHeartbeat:inRunLoopMode:']
        _,parent,child,_,_,size,ivars,methods=struct.unpack_from('<8I',terminal,0x4400)
        assert (literal(child),literal(parent),size,ivars,methods)==(b'ShellView',b'UITextView',420,0x6460,0x6220)
        assert struct.unpack_from('<I',terminal,0x4460)==(5,)
        assert [struct.unpack_from('<I',terminal,0x446c+i*12)[0] for i in range(5)]==[404,408,409,412,416]
        assert [literal(v) for v in struct.unpack_from('<3I',terminal,0x40e4)]==[
            b'setText:',b'setTextSize:',b'setTextFont:']
        assert [literal(v) for v in struct.unpack_from('<2I',terminal,0x40f8)]==[b'setEditable:',b'setAllowsRubberBanding:']
        category,cls,methods=struct.unpack_from('<3I',terminal,0x44e0)
        assert (literal(category),literal(cls),methods)==(b'black',b'UITextLoupe',0x64a0)
        next_list,count,sel,encoding,imp=struct.unpack_from('<5I',terminal,0x44a0)
        assert (next_list,count,literal(sel),literal(encoding),imp)==(
            0,1,b'drawRect:',b'v24@0:4{CGRect={CGPoint=ff}{CGSize=ff}}8',0x1e74)
        category,cls,methods=struct.unpack_from('<3I',terminal,0x4500)
        assert (literal(category),literal(cls),methods)==(b'disableAutoCaps',b'UIKeyboardImpl',0x64c0)
        assert struct.unpack_from('<2I',terminal,0x44c0)==(0,2)
        for i,(name,entry) in enumerate(((b'autoCorrectionPreference',0x1e50),(b'autoCapitalizationPreference',0x1e2c))):
            sel,encoding,imp=struct.unpack_from('<3I',terminal,0x44c8+12*i)
            assert (literal(sel),literal(encoding),imp)==(name,b'c8@0:4',entry)
        header='ARMv6 entry 1b70 segments 6 dylibs 9 imports 43 indirect 51 relocations 24\n'
        assert [literal(v) for v in struct.unpack_from('<6I',terminal,0x40f0)]==[
            b'setTextColor:',b'setBackgroundColor:',b'setEditable:',b'setAllowsRubberBanding:',
            b'displayScrollerIndicators',b'setOpaque:']
        assert (literal(0x36ec),literal(0x3720))==(b'/bin/login',b'/bin/sh')
        launch='darwinrun --display-info --focused-work-surface Terminal'
        logged=header+'<UIImage: 0x1c03c0>\nARM interpreted _exit\ndarwin: process exit '
        check('ordinary-mobileterminal',args.mobileterminal,[
            ('darwinrun Terminal',header+'ARM display metadata denied\ndarwin: process exit 1'),
            (launch,logged+'1')],
            resources=('Default.png','vanish.png'))
        # The original child and parent both exit(1). Prove this is the
        # no-shell branch followed by SIGCHLD and wait(&status), not merely
        # an earlier exit. Only the control copy returns WEXITSTATUS(status).
        control=out/'Wait.app'; control.mkdir(exist_ok=True)
        for name in ('Info.plist','Default.png','vanish.png'):
            shutil.copyfile(args.mobileterminal/name,control/name)
        changed=bytearray(terminal)
        assert struct.unpack_from('<3I',changed,0x1e00)==(0xe1a0000d,0xeb000470,0xe3a00001)
        assert struct.unpack_from('<2I',changed,0x22c4)==(0xeb00033a,0xe3a00001)
        struct.pack_into('<I',changed,0x22c8,0xe3a00025)  # child: mov r0,#37
        struct.pack_into('<I',changed,0x1e08,0xe5dd0001)  # parent: ldrb r0,[sp,#1]
        (control/'Terminal').write_bytes(changed)
        check('mobileterminal-wait',control,[(launch,logged+'37')],resources=('Default.png','vanish.png'))
        assert literal(0x3b48)==b'setTapDelegate:'
        check_terminal(args.mobileterminal,'mobileterminal-shell',('Default.png','vanish.png'),
                       header+'<UIImage: 0x1c03c0>\n','--terminal')
        # Keep the no-direct-import dependency check separate from the original.
        path=terminal.index(b'libarmfp.dylib\0')
        assert struct.unpack_from('<6I',terminal,path-24)==(12,40,24,1185779324,0,0)
        graph='ARM unsupported ObjC1 class graph; no entry'
        for label,offset,value,error in [
            ('armfp-required',path-12,0,'ARM resolved 73/73 references; required library unavailable: libarmfp.dylib; no entry'),
            ('wrong-lazy-slot',0x2ed8,0x405c,'ARM unsupported image profile; no entry'),
            ('class-padding',0x43b0,1,graph), ('category-size',0x44f4,20,graph),
            ('category-duplicate',0x4504,0x3844,graph), ('category-imp',0x44d0,0x6000,graph),
            ('category-class-method',0x450c,0x64c0,graph)]:
            changed=bytearray(terminal)
            struct.pack_into('<I',changed,offset,value)
            exe=out/(label+'.macho'); exe.write_bytes(changed)
            check(label,exe,[('darwinrun control',header+error+'\ndarwin: process exit 2')])
        # Only the observer copy changes entry code and redirects a class ref.
        subprocess.run(['clang-19','-target','armv6-none-eabi','-marm','-ffixed-r9','-Os','-ffreestanding',
                        '-c',root/'fixtures/arm1176-runner/category-client.c','-o','category.o'],cwd=out,check=True)
        subprocess.run(['ld.lld-19','-m','armelf','-Ttext=0x1b70','--section-start=.rodata=0x1c70',
                        '--oformat=binary','category.o','-o','category.code'],cwd=out,check=True)
        code=(out/'category.code').read_bytes()
        assert len(code)<=0x1e2c-0x1b70
        observer=bytearray(terminal)
        observer[0xb70:0xb70+len(code)]=code
        struct.pack_into('<I',observer,0x4000,0x3824)
        exe=out/'categories.macho'; exe.write_bytes(observer)
        check('categories',exe,[('darwinrun categories',header+'ARM interpreted _exit\ndarwin: process exit 151')])
        struct.pack_into('<I',observer,0xe50,0xe7f000f0)  # UDF at the second override
        exe=out/'category-trap.macho'; exe.write_bytes(observer)
        check('category-trap',exe,[('darwinrun categories',header+'ARM exception\ndarwin: process exit 1')])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('runner', 'translator', 'kernel', 'libsystem', 'build-dir'):
        parser.add_argument('--' + name, required=True, type=Path)
    parser.add_argument('--no-serial-kernel', type=Path, help='also test EOF/EACCES on a kernel whose realm omits the serial grant')
    parser.add_argument('--iphone-sdk', type=Path, help='compile SDK clients against these iPhoneOS headers')
    parser.add_argument('--cf-owner', type=Path, help='verify the 1A543a ramdisk CoreFoundation export offline; never package it')
    parser.add_argument('--legacy-crt', type=Path, help='also execute the archived iphone-dev csu/crt1.o startup prefix')
    parser.add_argument('--sudoku', type=Path, help='unchanged Sudoku.app/Sudoku in its original flat bundle (not redistributed)')
    parser.add_argument('--mobiletextedit', type=Path, help='exercise the original MobileTextEdit v0.1 TextEdit.app bundle')
    parser.add_argument('--mobiletextedit-020', type=Path, help='exercise the original MobileTextEdit 0.2.0 TextEdit.app bundle')
    parser.add_argument('--mobiletextedit-030', type=Path, help='exercise the original MobileTextEdit 0.3.0 TextEdit.app bundle')
    parser.add_argument('--mobiletextedit-031', type=Path, help='exercise the original MobileTextEdit 0.3.1 TextEdit.app bundle')
    parser.add_argument('--mobileterminal', type=Path, help='check binding of the original MobileTerminal v85 Terminal.app bundle')
    parser.add_argument('--mobileterminal-v69', type=Path, help='exercise the original MobileTerminal v69 Terminal.app bundle')
    parser.add_argument('--mobileterminal-r73', type=Path, help='exercise the original MobileTerminal r73 Terminal.app bundle')
    parser.add_argument('--mobileterminal-v19', type=Path, help='exercise the original split-editor MobileTerminal v19 bundle')
    parser.add_argument('--mobileterminal-r53', type=Path, help='exercise the original MobileTerminal R53 bundle')
    parser.add_argument('--mobileterminal-r54', type=Path, help='exercise the original MobileTerminal R54 bundle')
    parser.add_argument('--chess', type=Path, help='check binding of the original iPhone Chess r23 Chess.app bundle')
    args = parser.parse_args()
    if args.cf_owner and not args.iphone_sdk:
        parser.error('--cf-owner requires --iphone-sdk')
    root = Path(__file__).resolve().parents[1]
    src = root / 'fixtures/arm1176-runner'
    out = args.build_dir.resolve()
    app = out / 'Arm.app'
    resources = app / 'Contents/Resources'
    resources.mkdir(parents=True, exist_ok=True)
    (app / 'Contents/MacOS').mkdir(exist_ok=True)
    (app / 'Contents/Info.plist').write_bytes(plistlib.dumps({'CFBundleExecutable': 'arm'}))
    shutil.copyfile(args.runner, app / 'Contents/MacOS/arm')
    run = lambda *cmd: subprocess.run(cmd, check=True, cwd=out)
    if any((args.iphone_sdk, args.mobileterminal, args.mobileterminal_v69, args.mobileterminal_v19,
            args.mobileterminal_r53, args.mobileterminal_r54, args.mobileterminal_r73)):
        run('clang-19','-target','armv6-none-eabi','-marm','-ffixed-r9','-Os','-ffreestanding',
            '-fno-stack-protector','-c',src/'shell.c','-o','shell.o')
        run('ld.lld-19','-m','armelf','-T',src/'shell.ld','--oformat=binary','shell.o','-o','shell.text')
        run('clang-19','-target','armv6-none-eabi','-DGUEST_SHELL','-c',src/'exec-child.S','-o','sh.o')
        run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','sh.o','-o','sh')
    crt_clients = [('crt-common','crt-common',[]), ('crt-common','common-pointer',['-DCOMMON_POINTER'])]
    if args.legacy_crt:
        assert hashlib.sha256(args.legacy_crt.read_bytes()).hexdigest() == '12875045f6878ff0f3998f87d990f3fe25d82b677ee2dfacedb621b3c5b8a7ba'
        run('llvm-objcopy-19','--dump-section','__TEXT,__text=crt1.text',args.legacy_crt.resolve(),out/'crt1-copy.o')
        crt_clients.append(('crt-common','crt-historical',['-DHISTORICAL_CRT']))
    run('clang-19','-target','armv6-none-eabi','-c',src/'atoi-client.S','-o','atoi.o')
    run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','atoi.o','-o','atoi.macho')
    for client, exe, flags in [('exit-status','exit',[]), ('ordinal-client','ordinal',['-DORDINAL_CLIENT']),
                               ('ordinal-client','super',['-DORDINAL_CLIENT','-DSUPER_CLIENT']),
                               ('ordinal-client','stret',['-DORDINAL_CLIENT','-DSTRET_CLIENT']),
                               ('ordinal-client','super-stret',['-DORDINAL_CLIENT','-DSUPER_CLIENT','-DSTRET_CLIENT']),
                               *crt_clients,
                               ('point-client','point',[]),
                               ('color-client','color',[]),
                               *([('rune-client','rune',[]),('pipe-client','pipe',[])] if args.iphone_sdk else []),
                               ('mach-page-client','mach-page',[]), ('mach-page-client','mach-hook',['-DREQUIRE_MACH_INIT']),
                               ('termination-client','termination',[]),
                               ('termination-client','termination-thumb',['-DTHUMB_CLIENT']),
                               ('live-client','live-frame',['-DEH_FRAME']), ('live-client','live-bare',[]),
                               ('live-client','live-remove',['-DREMOVE_HOOK'])]:
        sdk = ['-DIPHONE_SDK','-isysroot',args.iphone_sdk.resolve()] if args.iphone_sdk and client in ('termination-client','mach-page-client','point-client','color-client','rune-client','pipe-client') else []
        mode = '-mthumb' if '-DTHUMB_CLIENT' in flags else '-marm'
        obj = out/(exe+'.client.o')
        run('clang-19', '-target', 'armv6-apple-ios2.0', mode, '-O1', '-ffreestanding',
            '-fno-stack-protector', *sdk, *flags, '-c', src / (client+'.c'), '-o', obj)
        run('llvm-objcopy-19', '--dump-section', '__TEXT,__text='+client+'.text', obj)
        wrapper = 'live-client.S' if client == 'live-client' else 'dynamic-exit.S'
        if client == 'crt-common': wrapper = 'crt-common.S'
        if client == 'mach-page-client': wrapper = 'mach-page-client.S'
        if client in ('point-client','color-client','rune-client','pipe-client'): wrapper = client+'.S'
        if client == 'termination-client':
            wrapper = 'termination-client.S'
            symbols = subprocess.check_output(['llvm-nm-19','--defined-only',obj], text=True)
            offsets = re.findall(r'^([0-9a-f]+) T _(\w+)$', symbols, re.M)
            (out/'termination-offsets.inc').write_text(''.join(f'.set off_{name},0x{addr}\n' for addr,name in offsets))
        if client in ('termination-client','rune-client','color-client','pipe-client'):
            # No unlinked imports or fixups may be lost when copying Clang's text.
            listing = subprocess.check_output(['llvm-objdump-19','--macho','--reloc',obj], text=True)
            assert 'Relocation information' not in listing, listing
        run('clang-19', '-target', 'armv6-none-eabi', *flags, '-c', src / wrapper, '-o', exe+'.o')
        run('ld.lld-19', '-m', 'armelf', '-Ttext=0', '--oformat=binary', exe+'.o', '-o', exe+'.macho')
    original = (out / 'exit.macho').read_bytes()
    u32 = lambda off: struct.unpack_from('<I', original, off)[0]
    pos = 28
    cmd = {}
    for _ in range(u32(16)):
        cmd.setdefault(u32(pos), []).append(pos)
        pos += u32(pos+4)
    pagezero, text, data, link = cmd[1]
    state, sym, dysym = cmd[5][0], cmd[2][0], cmd[11][0]
    pc, stub = u32(state+76), u32(text+56+68+32)
    listing = subprocess.check_output(['llvm-objdump-19','--macho','--indirect-symbols',out/'exit.macho'], text=True)
    assert listing.count('__exit') == 2
    common = f'ARMv6 entry {pc:x} segments 4 dylibs 1 imports 1 indirect 2 relocations 0'
    denied = 'ARM invalid dynamic image\ndarwin: process exit 2'
    unsupported = 'ARM unsupported dynamic bindings; no entry\ndarwin: process exit 2'
    lib = '/usr/lib/libSystem.B.dylib'
    cases = [('compiled', original, common + '\nARM interpreted _exit\ndarwin: process exit 67')]
    point = (out/'point.macho').read_bytes()
    entry = 0x1000+28+struct.unpack_from('<I',point,20)[0]
    point_header = f'ARMv6 entry {entry:x} segments 4 dylibs 2 imports 3 indirect 3 relocations 0\n'
    cases.append(('point-client',point,point_header+'ARM interpreted _exit\ndarwin: process exit 91'))
    wrong = bytearray(point)
    wrong[8192+12+7] = 1  # bind the point query to libSystem instead of CoreGraphics
    cases.append(('point-ordinal',wrong,point_header+'ARM resolved 2/3 references; first unsupported 2004 _CGRectContainsPoint from '+lib+'\n'+unsupported))
    cases.append(('putchar-ordinal',point.replace(b'_CGRectContainsPoint', b'_putchar'.ljust(len('_CGRectContainsPoint'), b'\0')),
                  point_header+'ARM resolved 2/3 references; first unsupported 2004 _putchar from '
                  '/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics\n'+unsupported))
    for label,n,reply in [('mach-page',5,'ARM interpreted _exit\ndarwin: process exit 71'),
                          ('mach-hook',6,'ARM interpreted _exit\ndarwin: process exit 71')]:
        payload = (out/(label+'.macho')).read_bytes()
        entry = 0x1000+28+struct.unpack_from('<I',payload,20)[0]
        cases.append((label,payload,f'ARMv6 entry {entry:x} segments 4 dylibs 1 imports {n} indirect {n} relocations 0\n'+reply))
    for _, label, _ in crt_clients:
        payload = (out/(label+'.macho')).read_bytes()
        entry = 0x1000+28+struct.unpack_from('<I',payload,20)[0]
        header = f'ARMv6 entry {entry:x} segments 5 dylibs 1 imports 1 indirect 1 relocations 0'
        if label == 'common-pointer':
            header = f'ARMv6 entry {entry:x} segments 4 dylibs 1 imports 1 indirect 2 relocations 0'
            changed = bytearray(payload)
            struct.pack_into('<I',changed,4100,0x7004)  # valid neighbor, wrong definition
            cases.append(('mismatched-common-pointer',changed,denied))
        cases.append((label,payload,header+'\nARM interpreted _exit\ndarwin: process exit 51'))
        if label == 'crt-common':
            segment = payload.index(b'__DATA__')-8
            profile = header+'\nARM unsupported image profile; no entry\ndarwin: process exit 2'
            for bad, off, value, reason in [
                    ('common-name',segment+56,0x41414141,profile), ('common-fileoff',segment+56+40,4,denied),
                    ('common-wx',segment+44,7,denied), ('common-size',segment+56+36,4097,denied),
                    ('common-export-end',8192+8,0x7014,profile), ('common-weak-definition',8192+4,0x0080030f,profile),
                    ('common-export-alien',8192+4,0x0010020f,profile), ('common-export-name',8192,0xffffffff,profile)]:
                changed = bytearray(payload)
                struct.pack_into('<I',changed,off,value)
                cases.append((bad,changed,reason))
    for label in ('termination','termination-thumb'):
        termination = (out/(label+'.macho')).read_bytes()
        entry = 0x1000+28+struct.unpack_from('<I',termination,20)[0]
        cases.append((label, termination, f'ARMv6 entry {entry:x} segments 4 dylibs 1 imports 5 indirect 5 relocations 0'
                      '\nARM interpreted _exit\ndarwin: process exit 231'))
    # exit without an explicit _exit or atexit import still terminates normally.
    cases.append(('empty-exit',original.replace(b'__exit\0',b'_exit\0\0'),cases[0][2]))
    for label, status in [('live-frame',91), ('live-bare',61)]:
        payload=(out/(label+'.macho')).read_bytes()
        entry=0x1000+28+struct.unpack_from('<I',payload,20)[0]
        live_header=f'ARMv6 entry {entry:x} segments 4 dylibs 1 imports 9 indirect 9 relocations 0'
        cases.append((label,payload,f'{live_header}\nARM interpreted _exit\ndarwin: process exit {status}'))
        if label == 'live-frame':
            frames=subprocess.check_output(['llvm-dwarfdump-19','--eh-frame',out/(label+'.macho')],text=True)
            fde=re.search(r'FDE cie=00000000 pc=([0-9a-f]+)\.\.\.',frames)
            assert fde and 'DW_CFA_def_cfa: SP +0' in frames, frames
            callback=int(fde[1],16)-0x1000
            for control, instruction in [('header-write',0xe5800000), ('header-fetch',0xe12fff10)]:
                # The real dyld hook receives the mapped header in r0. It is R, not RW or RX.
                changed=bytearray(payload)
                struct.pack_into('<I',changed,callback,instruction)
                cases.append((control,changed,live_header+'\nARM memory denied\ndarwin: process exit 1'))
        else:
            cases.append(('live-remove',(out/'live-remove.macho').read_bytes(),live_header+'\n'
                          'ARM resolved 8/9 references; first unsupported 201c __dyld_register_func_for_remove_image from '+lib+'\n'+unsupported))
    # Binding claims only the one declared slot. The same compiled result
    # must not reach _exit through a neighboring word or by fetching RW data.
    stuboff = u32(text+56+68+40)
    for label, offset, instruction in [('unbound-neighbor', stuboff+8, 0x2004),
                                       ('fetch-data', stuboff+4, 0xe12fff1c)]:  # bx ip
        changed = bytearray(original)
        struct.pack_into('<I', changed, offset, instruction)
        cases.append((label, changed, common + '\nARM memory denied\ndarwin: process exit 1'))
    for label, off, val in [
        ('wrong-subtype',8,9), ('truncated-command',state+4,80), ('wrong-state',state+8,2),
        ('thumb-entry',state+80,32), ('entry-in-pointer',state+76,0x2000), ('entry-in-header',state+76,0x1010),
        ('overlap',data+24,0x1000), ('writable-code',text+44,7), ('past-eof',link+36,0xffffffff),
        ('section-fileoff',text+56+40,0), ('bad-dylib-offset',cmd[12][0]+8,16),
        ('bad-symbol-range',sym+8,0xfffffff0), ('bad-strx',u32(sym+8),0xffffffff),
        ('wrong-ordinal',u32(sym+8)+4,0x02010001), ('local-indirect',u32(dysym+56),0x80000000),
        ('slot-range',data+56+60,200), ('bad-stub-stride',text+56+68+64,0), ('unknown-command',cmd[14][0],0x777),
        ('unhandled-signature',cmd[14][0],0x1d)]:
        changed = bytearray(original)
        struct.pack_into('<I',changed,off,val)
        cases.append((label,changed,denied))
    for label, old, new, symname, provider in [
        ('missing-import',b'__exit\0',b'__nope\0','__nope',lib),
        ('wrong-provider',lib.encode(),lib.replace('System','Boguss').encode(),'__exit',lib.replace('System','Boguss'))]:
        assert original.count(old) == 1 and len(old) == len(new)
        cases.append((label,original.replace(old,new),f'{common}\nARM resolved 0/2 references; first unsupported {stub:x} {symname} from {provider}\n{unsupported}'))
    ordinal = (out/'ordinal.macho').read_bytes()
    listing = subprocess.check_output(['llvm-objdump-19','--macho','--reloc',out/'ordinal.macho'], text=True)
    assert 'VANILLA False     _errno' in listing, listing
    word = lambda off: struct.unpack_from('<I', ordinal, off)[0]
    pos = 28
    for _ in range(word(16)):
        if word(pos) == 5: ordinal_pc = word(pos+76)
        if word(pos) == 2: symbols = word(pos+8)
        if word(pos) == 11: reloc = word(pos+64)
        pos += word(pos+4)
    header = f'ARMv6 entry {ordinal_pc:x} segments 4 dylibs 2 imports 4 indirect 5 relocations 1'
    cases.append(('ordinal-client',ordinal,header+'\nARM interpreted _exit\ndarwin: process exit 40'))
    for send in ('super','stret','super-stret'):
        cases.append((send+'-client',(out/(send+'.macho')).read_bytes(),header+'\nARM interpreted _exit\ndarwin: process exit 42'))
    for label, offset, value, expected in [
            ('misbound-ordinal',symbols+12+4,0x02000001,header+'\nARM resolved 5/6 references; first unsupported 2004 _objc_msgSend from '+lib+'\n'+unsupported),
            ('addend-outside-export',4112,4,header+'\nARM resolved 5/6 references; first unsupported 2010 _errno from '+lib+'\n'+unsupported),
            ('missing-addend',4112,0,header+'\nARM interpreted _exit\ndarwin: process exit 1'),
            ('reloc-in-rx',reloc,ordinal_pc,denied), ('reloc-in-slot',reloc,0x2000,denied),
            ('pcrel-reloc',reloc+4,0x0d000003,denied), ('short-reloc',reloc+4,0x0a000003,denied)]:
        changed = bytearray(ordinal)
        struct.pack_into('<I',changed,offset,value)
        cases.append((label,changed,expected))
    if args.sudoku:
        release = args.sudoku.read_bytes()
        assert hashlib.sha256(release).hexdigest() == '1e6599a692bf3882d40c321515d730ebca98e37cba80489ad44ffaffddf3624c'
        if args.legacy_crt:
            # Compare the executed public object fragments, not private app code embedded in the fixture.
            crt = (out/'crt1.text').read_bytes()
            for lo, hi in [(0,0x1c),(0x44,0x120),(0x180,0x194),(0x1bc,0x224)]:
                assert crt[lo:hi] == release[0x1310+lo:0x1310+hi]
        cases.append(('Sudoku', release, 'ARMv6 entry 2310 segments 6 dylibs 10 imports 56 indirect 72 relocations 36\n'
                      'ARM display metadata denied\ndarwin: process exit 1'))
        wrong_gs=bytearray(release)
        assert wrong_gs[0x77b7]==6  # GraphicsServices ordinal of nlist 164
        wrong_gs[0x77b7]=3          # UIKit is not an alias for GraphicsServices
        cases.append(('misbound-gs',wrong_gs,'ARMv6 entry 2310 segments 6 dylibs 10 imports 56 indirect 72 relocations 36\n'
                      'ARM resolved 106/108 references; first unsupported 5eb4 _GSEventGetLocationInWindow from /System/Library/Frameworks/UIKit.framework/UIKit\n'+unsupported))
        # A supported import is still wrong when the stub actually jumps via
        # a different lazy slot. Changing its nlist alone must not enter CRT.
        for label, index in [('gs-ordinal',164),('ui-ordinal',165),('objc-ordinal',182)]:
            changed = bytearray(release)
            struct.pack_into('<I', changed, 31452, index)
            cases.append((label, changed, 'ARMv6 entry 2310 segments 6 dylibs 10 imports 56 indirect 72 relocations 36\n'
                          'ARM unsupported image profile; no entry\ndarwin: process exit 2'))
        damaged = bytearray(release)
        # LLVM reports 36 external VANILLA relocations. The last one's target
        # must be writable data even if every preceding import was well formed.
        struct.pack_into('<I',damaged,31164+35*8,0x2310)
        cases.append(('bad-release-relocation',damaged,denied))
    boot = runpy.run_path(str(root/'scripts/check-arm1176-sudoku.py'))['boot']
    for start in range(0,len(cases),64):  # at most 64 selected resource files per bundle
        label = 'arm-dynamic' if not start else f'arm-dynamic-{start}'
        combined = out / (label+'.bin')
        pack = [sys.executable,root/'scripts/pack-sci-image.py',args.kernel,combined,f'20:{app}',f'21:{args.libsystem}']
        commands = []
        for name, contents, expected in cases[start:start+64]:
            (resources / name).write_bytes(contents)
            pack.extend(['--bundle-resource',name])
            commands.append((f'darwinrun arm /Applications/Arm.app/Contents/Resources/{name}',expected))
        subprocess.run(pack,check=True)
        boot(combined,[*commands,commands[0]],out/(label+'-serial.log'))
    ordinary_launches(root, out, args, cases, common, boot)
    if args.iphone_sdk:
        runpy.run_path(str(src/'check-log.py'))['check'](args,out/'log',boot)
        runpy.run_path(str(src/'check-cfstring.py'))['check'](args,out/'cfstring',boot)
        runpy.run_path(str(src/'check-heap.py'))['check'](args,out/'heap',boot)
        subprocess.run([sys.executable,src/'check-resource-stdio.py','--iphone-sdk',args.iphone_sdk,
                        '--build-dir',out/'stdio','--kernel',args.kernel,'--libsystem',args.libsystem,
                        *(['--no-serial-kernel',args.no_serial_kernel] if args.no_serial_kernel else []),
                        '--translator',args.translator,*(['--sudoku',args.sudoku] if args.sudoku else [])],check=True)


if __name__ == '__main__':
    main()
