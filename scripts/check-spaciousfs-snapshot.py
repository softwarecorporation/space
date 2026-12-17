#!/usr/bin/env python3
"""Round-trip a real v1 fixture and verify rejected snapshots leave no output."""

import os
from pathlib import Path
import runpy
import subprocess
import tempfile
import unittest

from cryptography.exceptions import InvalidTag


HERE = Path(__file__).resolve().parent
snapshot = runpy.run_path(str(HERE / 'spaciousfs-snapshot.py'))['snapshot']
fixture = runpy.run_path(str(HERE / 'check-spaciousfs-ops.sh'))['c_source']


class SnapshotTest(unittest.TestCase):
    def test_offline_volume(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            program = root / 'volume'
            image, archive, restored = root / 'disk', root / 'snapshot', root / 'restored'
            source = fixture.split('int main(void)')[0] + r'''
int main(int argc, char **argv) {
  reset_ram(1);
  if (argc == 1) {
    spaciousfs_init();
    CHECK(spaciousfs_format() == 0);
    CHECK(spaciousfs_write(cstr("/notes"), cstr("private notes"), 13) == 0);
    spaciousfs_sync();
    CHECK(fwrite(disk, 1, sizeof(disk), stdout) == sizeof(disk));
  } else {
    CHECK(fread(disk, 1, sizeof(disk), stdin) == sizeof(disk));
    spaciousfs_init();
    char buf[32];
    CHECK(spaciousfs_read(cstr("/notes"), (intptr_t)buf, sizeof(buf)) == 13);
    CHECK(memcmp(buf, "private notes", 13) == 0);
  }
  return failures != 0;
}
'''
            subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-x', 'c', '-', '-o', program],
                           input=source, text=True, check=True)
            with image.open('wb') as out:
                subprocess.run([program], stdout=out, check=True)
            password = os.urandom(32)
            snapshot('create', image, archive, password)
            original = archive.read_bytes()
            self.assertLess(len(original), image.stat().st_size)
            self.assertNotIn(b'private notes', original)
            self.assertEqual(archive.stat().st_mode & 0o077, 0)
            with self.assertRaises(InvalidTag):
                snapshot('restore', archive, restored, os.urandom(32))
            for offset in (8, 25, 40, -1):
                damaged = bytearray(original)
                damaged[offset] ^= 1
                archive.write_bytes(damaged)
                with self.assertRaises(InvalidTag):
                    snapshot('restore', archive, restored, password)
                self.assertFalse(restored.exists())
            archive.write_bytes(original)
            snapshot('restore', archive, restored, password)
            self.assertEqual(image.read_bytes(), restored.read_bytes())
            with restored.open('rb') as disk:
                subprocess.run([program, 'mount'], stdin=disk, check=True)
            with self.assertRaises(FileExistsError):
                snapshot('create', image, archive, password)
            self.assertEqual(archive.read_bytes(), original)
            with self.assertRaises(ValueError):
                snapshot('create', archive, root / 'foreign', password)
            self.assertFalse((root / 'foreign').exists())


if __name__ == '__main__':
    unittest.main()
