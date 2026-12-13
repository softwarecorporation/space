"""Boot the SDK-linked parent with one selected, static x86_64 helper."""
from pathlib import Path
import plistlib
import runpy
import shutil
import subprocess
import sys


def main():
    kernel, providers, out = map(Path, sys.argv[1:])
    here = Path(__file__).resolve().parent
    scripts = here.parents[1] / 'scripts'
    app = out / 'Parent.app'
    contents = app / 'Contents'
    resources = contents / 'Resources'
    resources.mkdir(parents=True, exist_ok=True)
    (contents / 'MacOS').mkdir(exist_ok=True)
    (contents / 'Info.plist').write_bytes(plistlib.dumps({'CFBundleExecutable': 'Parent'}))
    shutil.copyfile(here / 'child.macho', contents / 'MacOS/Parent')
    child = resources / 'child'
    subprocess.run(['nasm', '-f', 'bin', here / 'child.asm', '-o', child], check=True)
    shutil.copyfile(child, resources / 'data')
    (resources / 'broken').write_bytes(b'BAD!' + child.read_bytes()[4:])

    image = out / 'child.bin'
    subprocess.run([sys.executable, scripts / 'pack-sci-image.py', kernel, image,
                    f'20:{app}', f'21:{providers / "libsystem.bin"}',
                    '--bundle-helper', 'child', '--bundle-resource', 'data',
                    '--bundle-helper', 'broken'], check=True)
    boot = runpy.run_path(str(scripts / 'check-arm1176-sudoku.py'))['boot']
    boot(image, [('darwinrun Parent', 'darwin: process exit 0')] * 2, out / 'child.log')

    shutil.copyfile(here / 'task.macho', contents / 'MacOS/Parent')
    lsof = out / 'lsof.macho'
    subprocess.run(['nasm', '-f', 'bin', here.parents[1] / 'services/darwin-lsof.asm', '-o', lsof], check=True)
    cases = [('resource', 'foundation', []), ('helper', 'foundation', []), ('lsof', 'foundation', [])]
    if (providers / 'foundation-xml.bin').exists():
        for role in ('helper', 'lsof'):
            cases.append((role, 'foundation-xml', [f'43:{providers / "xml.bin"}']))
    for role, variant, extra in cases:
        image = out / f'task-{role}-{variant}.bin'
        mode = 'lsof' if role == 'lsof' else 'child'
        grant = ['--darwin-lsof', lsof] if role == 'lsof' else [f'--bundle-{role}', 'child']
        subprocess.run([sys.executable, scripts / 'pack-sci-image.py', kernel, image,
                        f'20:{app}', f'21:{providers / "libsystem.bin"}',
                        f'23:{providers / variant}.bin', f'24:{providers / "libobjc.bin"}',
                        f'29:{providers / "corefoundation.bin"}', *extra, *grant], check=True)
        expected = 'darwin: process exit 127' if role == 'resource' else f'NSTask: {mode} PASS\ndarwin: process exit 0'
        boot(image, [(f'darwinrun Parent {mode}', expected)] * 2, image.with_suffix('.log'))


if __name__ == '__main__':
    main()
