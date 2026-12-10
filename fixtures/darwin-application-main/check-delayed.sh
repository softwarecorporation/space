#!/usr/bin/env bash
set -euo pipefail
sdk=$(realpath "${1:?usage: check-delayed.sh SDK KERNEL PROVIDERS OUT [OLD_PROVIDERS [NO_TIMER_KERNEL]]}")
kernel=$(realpath "$2"); providers=$(realpath "$3"); out=$(realpath -m "$4")
here=$(dirname "$(realpath "$0")"); root=$(realpath "$here/../..")
app="$out/LaunchProbe.app/Contents"; mkdir -p "$app/MacOS" "$app/Resources/Base.lproj"
export TMPDIR="$out"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
  -fno-objc-arc -fno-stack-protector -c "$here/delayed.m" -o "$out/delayed.o"
clang-19 -target x86_64-apple-macos10.12 -c "$here/../darwin-mach-ports/traps.S" -o "$out/traps.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
  "$out/delayed.o" "$out/traps.o" -framework AppKit -framework Foundation -lobjc -lSystem -o "$out/delayed.macho"
cp "$here/Info.plist" "$app/Info.plist"
python3 "$here/make-nib.py" > "$app/Resources/Base.lproj/Startup.nib"
python3 - "$root" "$kernel" "$providers" "$out" "${5:-}" "${6:-}" <<'PY'
from pathlib import Path
import runpy, shutil, subprocess, sys
root,kernel,p,out=map(Path,sys.argv[1:5]); old,denied=sys.argv[5:]
app=out/'LaunchProbe.app'; boot=runpy.run_path(str(root/'scripts/check-arm1176-sudoku.py'))['boot']
new=out/'delayed.macho'; zero=root/'fixtures/darwin-application-main/application-main.macho'
def run(label, exe, system, foundation, objc, commands, k=kernel, xml=False):
    shutil.copyfile(exe,app/'Contents/MacOS/LaunchProbe'); image=out/(label+'.bin')
    fnd=foundation/('foundation-xml.bin' if xml else 'foundation.bin')
    subprocess.run([sys.executable,root/'scripts/pack-sci-image.py',k,image,f'20:{app}',
                    f'21:{system}/libsystem.bin',f'23:{fnd}',f'24:{objc}/libobjc.bin',
                    f'27:{p}/appkit.bin',f'29:{p}/corefoundation.bin',*([f'43:{p}/xml.bin'] if xml else [])],check=True)
    boot(image,commands,out/(label+'.log'),qemu_args=('-icount','shift=3,sleep=off'))
ok='delayed selectors: PASS\ndarwin: process exit 0'; refusal='darwin: process exit 127'
launch='launch: init\nlaunch: awake\nlaunch: will\nlaunch: did\ndarwin: process exit 0'
run('delayed',new,p,p,p,[('darwinrun launch',ok)]*2)
if (p/'foundation-xml.bin').exists(): run('xml',new,p,p,p,[('darwinrun launch',ok)],xml=True)
run('zero',zero,p,p,p,[('darwinrun launch',launch),('darwinrun launch scalar','scalar queued\n'+refusal),
                       ('darwinrun launch positive','darwin: process exit 16')])
if old:
    old=Path(old).resolve()
    run('before',new,old,old,old,[('darwinrun launch',refusal)])
    run('original-system',zero,old,p,p,[('darwinrun launch',launch),('darwinrun launch positive',refusal)])
    run('original-foundation',zero,p,old,p,[('darwinrun launch',launch)])
    run('original-objc',zero,p,p,old,[('darwinrun launch',launch)])
if denied:
    run('no-timer',zero,p,p,p,[('darwinrun launch positive',refusal),('darwinrun launch',launch)],Path(denied).resolve())
PY
