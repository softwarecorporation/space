"""Stage only authored files; case names determine the two manifest inputs."""
from pathlib import Path
import plistlib
import shutil
import sys

dest, case = Path(sys.argv[1]), sys.argv[2]
src = Path(__file__).resolve().parent
shutil.copytree(src.parent / 'darwin-image-classes/ImageClasses.app', dest, dirs_exist_ok=True)
c = dest / 'Contents'
shutil.copyfile(src / 'client.macho', c / 'MacOS/ImageClasses')
main = {'CFBundleExecutable': 'ImageClasses', 'NSMainNibFile': 'Stub'}
framework = {'CFBundleExecutable': 'Markers', 'CFBundleIdentifier': 'net.other.plugin'}
main.update(SUDefaultsDomain='actual.main.domain', Enabled=True, Items=['first', 'second'], Empty='')
if case != 'selected':
    main.update(Oversized='x' * 1024, TooMany=['x'] * 33)
framework.update(SUDefaultsDomain='actual.plugin.domain', Enabled=False, PluginOnly='present')
if case != 'missing-key':
    main['CFBundleIdentifier'] = 'org.example.host'
if case == 'missing-key':
    del framework['CFBundleIdentifier']
if case == 'wrong-type':
    main['CFBundleIdentifier'] = True
if case == 'not-selected':
    del main['NSMainNibFile']
(c / 'Resources').mkdir(exist_ok=True)
(c / 'Resources/Stub.nib').write_bytes(b'stage manifest, not AppKit startup')
(c / 'Info.plist').write_bytes(plistlib.dumps(main))
f = c / 'Frameworks/Markers.framework/Versions/A/Resources/Info.plist'
f.parent.mkdir(exist_ok=True)
raw = plistlib.dumps(framework)
if case == 'wrong-type':
    raw = raw.replace(b'</dict>', b'<key>CFBundleIdentifier</key><string>duplicate</string></dict>')
if case == 'truncated':
    raw = raw[:-12]
f.write_bytes(raw)
