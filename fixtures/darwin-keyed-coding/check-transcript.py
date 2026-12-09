"""Validate the bytes actually returned by the guest, not a second self-roundtrip."""
from pathlib import Path
import plistlib
import sys

lines = Path(sys.argv[1]).read_text().splitlines()
encoded = lines[lines.index('space> darwinrun coding guest') + 1]
archive = plistlib.loads(bytes.fromhex(encoded))
objects = archive['$objects']
root = objects[archive['$top']['root'].data]
assert archive['$archiver'] == 'NSKeyedArchiver' and archive['$version'] == 100000
assert objects[0] == '$null' and objects[root['$class'].data] == {
    '$classname': 'KeyedProbe', '$classes': ['KeyedProbe', 'NSObject']}
assert (objects[root['name'].data], root['keyCode'], root['modifiers']) == ('Independent', -17, 4886718345)
assert lines[lines.index('space> darwinrun coding apple'):lines.index('space> halt')] == [
    'space> darwinrun coding apple', 'Apple ZKHotKey -> KeyedProbe: MoveToBottomHalf 125 2304',
    'darwin: process exit 0', 'space> darwinrun coding guest', encoded,
    'Guest NSCoding: Independent -17 4886718345', 'darwin: process exit 0', 'space> darwinrun coding reject',
    'Rejected unknown/provider class, invalid UID, cycle and truncated archive before callback', 'darwin: process exit 0']
print('PASS: Apple archive -> guest NSCoding; guest NSCoding -> plistlib; refusal and recovery')
