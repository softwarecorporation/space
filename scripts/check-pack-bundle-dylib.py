"""Exercise bundle-local dylib selection through the boot image packer's CLI."""
from contextlib import redirect_stdout
import io
from pathlib import Path
import plistlib
import runpy
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

PACKER = Path(__file__).with_name('pack-sci-image.py')


def path_command(cmd, value):
    header = 12 if cmd == 0x8000001c else 24
    size = (header + len(value) + 8) & -8
    return struct.pack('<3I', cmd, size, header).ljust(header, b'\0') + value.ljust(size - header, b'\0')


def image(kind, *commands, embedded=False):
    if embedded:  # Framing only; the simulated verifier does not authenticate these bytes.
        commands += (struct.pack('<4I', 0x1d, 16, 48 + sum(map(len, commands)), 16),)
    table = b''.join(commands)
    header = struct.pack('<8I', 0xfeedfacf, 0x01000007, 3, kind, len(commands), len(table), 0, 0)
    return header + table + (bytes(16) if embedded else b'')


class BundleDylib(unittest.TestCase):
    name = b'@rpath/Local.framework/Local'
    load = path_command(12, name)
    rpath = path_command(0x8000001c, b'@executable_path/../Frameworks')
    library = image(6, path_command(13, name))

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.app = self.root / 'Fixture.app'
        contents = self.app / 'Contents'
        self.exe = contents / 'MacOS/Test'
        self.dylib = contents / 'Frameworks/Local.framework/Local'
        self.exe.parent.mkdir(parents=True)
        self.dylib.parent.mkdir(parents=True)
        (contents / 'Info.plist').write_bytes(plistlib.dumps({'CFBundleExecutable': 'Test'}))
        self.exe.write_bytes(image(2, self.load, self.rpath))
        self.dylib.write_bytes(self.library)
        self.kernel = self.root / 'kernel'
        self.kernel.write_bytes(bytes(4096))

    def pack(self, *extra, reject=None, source=True):
        output = self.root / 'boot'
        output.unlink(missing_ok=True)
        specs = [f'20:{self.app}'] if source else []
        result = subprocess.run([sys.executable, PACKER, self.kernel, output, *specs, *extra],
                                capture_output=True, text=True)
        if reject:
            self.assertNotEqual(result.returncode, 0)
            self.assertIn(reject, result.stderr)
            self.assertFalse(output.exists())
            return
        self.assertEqual(result.returncode, 0, result.stderr)
        return self.records()

    def records(self, verified=False):
        boot = (self.root / 'boot').read_bytes()
        table = struct.unpack_from('<Q', boot, 0xf00)[0] - 0x100000
        _, count = struct.unpack_from('<QQ', boot, table)
        records = {}
        for i in range(count):
            kind, addr, size, flags = struct.unpack_from('<4Q', boot, table + 16 + 32 * i)
            self.assertEqual(flags, int(verified and kind == 34))
            self.assertNotIn(kind, records)
            offset = addr - 0x100000
            records[kind] = boot[offset:offset + size]
        return records

    def test_executable_file_is_opt_in_data_only(self):
        self.exe.write_bytes(image(2) + b'\0exact payload\xff')
        default = self.pack()
        self.assertNotIn(26, default)
        records = self.pack('--bundle-executable-file')
        path = b'/Applications/Fixture.app/Contents/MacOS/Test\0'
        self.assertEqual(records[25], (b'executable_path=' + path).ljust(4096, b'\0'))
        main = self.exe.read_bytes()
        self.assertEqual(records.pop(26), struct.pack('<8sII', b'SPBFILE1', len(path), len(main)) + path + main)
        self.assertEqual(records, default)

    def test_executable_file_requires_mac_app(self):
        option = '--bundle-executable-file'
        error = 'requires a macOS .app directory'
        self.pack(option, source=False, reject=error)
        self.pack(option, f'20:{self.exe}', source=False, reject=error)
        other = self.app.rename(self.root / 'Fixture.bundle')
        self.pack(option, f'20:{other}', source=False, reject=error)
        other.rename(self.app)
        target = self.exe.rename(self.exe.with_name('Other'))
        self.exe.symlink_to(target.name)
        self.pack(option, reject='redirected bundle executable')
        (self.app / 'Contents/Info.plist').rename(self.app / 'Info.plist')
        target.rename(self.app / 'Test')
        self.pack(option, reject=error)

    def test_executable_file_counts_toward_bundle_limits(self):
        option = '--bundle-executable-file'
        resources = self.app / 'Contents/Resources'
        resources.mkdir()
        selections = []
        for i in range(64):
            (resources / str(i)).touch()
            selections.append(f'--bundle-resource={i}')
        self.assertIn(26, self.pack(option, *selections[:63]))
        self.pack(option, *selections, reject='exceeds 64 files')
        limit = 2 * 1024 * 1024
        (resources / '0').write_bytes(bytes(limit - 100))
        self.pack(option, selections[0], reject=f'bundle record exceeds {limit} bytes')
        self.exe.write_bytes(image(2).ljust(limit, b'\0'))
        self.pack(option, reject=f'bundle record exceeds {limit} bytes')

    def test_verification_requires_mac_app(self):
        self.pack('--verify-developer-id', source=False, reject='requires a selected bundled framework')
        self.pack('--verify-developer-id', f'20:{self.exe}', source=False, reject='requires a macOS .app')
        self.pack('--verify-developer-id', reject=('Developer ID verification failed' if sys.platform == 'darwin'
                                                  else 'requires macOS /usr/bin/codesign'))

    @unittest.skipUnless(sys.platform == 'darwin', 'requires Apple codesign')
    def test_valid_ad_hoc_signature_is_not_developer_id(self):
        shutil.rmtree(self.app / 'Contents/Frameworks')
        shutil.copy('/bin/echo', self.exe)
        subprocess.run(['/usr/bin/codesign', '--force', '--sign', '-', self.app], check=True)
        subprocess.run(['/usr/bin/codesign', '--verify', '--deep', '--strict', self.app], check=True)
        self.pack('--verify-developer-id', reject='Developer ID verification failed')

    def simulated_verification(self, verifier, *extra):
        # Exercise the CLI's snapshot and refusal paths without a substitute verifier in production.
        output = self.root / 'boot'
        output.unlink(missing_ok=True)
        argv = [str(PACKER), str(self.kernel), str(output), f'20:{self.app}', '--verify-developer-id', *extra]
        with patch.object(sys, 'argv', argv), patch.object(sys, 'platform', 'darwin'), \
                patch.object(subprocess, 'run', side_effect=verifier), redirect_stdout(io.StringIO()):
            runpy.run_path(str(PACKER))

    def verification_fixture(self):
        self.exe.write_bytes(image(2, self.load, self.rpath, embedded=True))
        self.dylib.write_bytes(image(6, path_command(13, self.name), embedded=True))
        envelope = self.app / 'Contents/_CodeSignature/CodeResources'
        envelope.parent.mkdir()
        envelope.write_bytes(plistlib.dumps({'files2': {'Frameworks/Local.framework': {'cdhash': bytes(20)}}}))
        return envelope

    def test_snapshot_and_selected_version(self):
        self.verification_fixture()
        library = self.dylib.read_bytes()
        target = self.dylib.parent / 'Versions/A/Local'
        target.parent.mkdir(parents=True)
        (target.parent.parent / 'Current').symlink_to('A')
        self.dylib.rename(target)
        self.dylib.symlink_to('Versions/Current/Local')
        resource = self.app / 'Contents/Resources/message'
        resource.parent.mkdir()
        resource.write_bytes(b'original resource')
        main = self.exe.read_bytes()

        def verify(cmd, *, check):
            for path in (self.exe, target, resource):
                path.write_bytes(b'changed at source')

        self.simulated_verification(verify, '--bundle-resource', 'message', '--bundle-executable-file')
        records = self.records(verified=True)
        self.assertEqual(self.exe.read_bytes(), b'changed at source')
        self.assertEqual(records[20], main)
        path = b'/Applications/Fixture.app/Contents/MacOS/Test\0'
        row = struct.pack('<8sII', b'SPBFILE1', len(path), len(main)) + path + main
        self.assertTrue(records[26].endswith(b'original resource' + row))
        self.assertEqual(records[34], library)

    def test_failed_verifier_never_emits(self):
        self.verification_fixture()
        for failure in (FileNotFoundError(), [None, subprocess.CalledProcessError(3, 'codesign')],
                        [None, None, subprocess.CalledProcessError(1, 'codesign')]):
            with self.assertRaisesRegex(SystemExit, 'Developer ID verification failed'):
                self.simulated_verification(failure)
            self.assertFalse((self.root / 'boot').exists())

    def test_seal_and_bundle_identity_required(self):
        self.verification_fixture().unlink()
        with self.assertRaisesRegex(SystemExit, 'missing nested framework code seal'):
            self.simulated_verification([None])
        other = self.dylib.parent.with_name('Other.framework') / 'Local'
        other.parent.mkdir()
        self.dylib.rename(other)
        self.dylib.symlink_to('../Other.framework/Local')
        with self.assertRaisesRegex(SystemExit, 'not its named framework executable'):
            self.simulated_verification([None])
        self.dylib.unlink()
        self.dylib.symlink_to(other)
        with self.assertRaisesRegex(SystemExit, 'absolute symlink'):
            self.simulated_verification([])
        self.assertFalse((self.root / 'boot').exists())

    def test_embedded_signature_required(self):
        self.verification_fixture()
        for blob in (self.library, self.dylib.read_bytes() + b'uncovered trailer'):
            self.dylib.write_bytes(blob)
            with self.assertRaisesRegex(SystemExit, 'MH_DYLIB'):
                self.simulated_verification([None, None, None])
            self.assertFalse((self.root / 'boot').exists())

    def test_named_version_cannot_redirect(self):
        self.verification_fixture()
        name = b'@rpath/Local.framework/Versions/A/Local'
        target = self.dylib.parent / 'Versions/B/Local'
        target.parent.mkdir(parents=True)
        (target.parent.parent / 'A').symlink_to('B')
        target.write_bytes(image(6, path_command(13, name), embedded=True))
        self.exe.write_bytes(image(2, self.rpath, path_command(12, name), embedded=True))
        with self.assertRaisesRegex(SystemExit, 'redirected framework version'):
            self.simulated_verification([None])
        self.assertFalse((self.root / 'boot').exists())

    def test_exact_payload_through_internal_framework_link(self):
        target = self.dylib.parent / 'Versions/A/Local'
        target.parent.mkdir(parents=True)
        self.dylib.rename(target)
        self.dylib.symlink_to('Versions/A/Local')
        self.assertEqual(self.pack()[34], self.library)

    def test_main_loader_path(self):
        loader = path_command(0x8000001c, b'@loader_path/../Frameworks')
        self.exe.write_bytes(image(2, self.load, loader))
        self.assertEqual(self.pack()[34], self.library)
        self.exe.write_bytes(image(2, self.load, loader, self.rpath))
        self.pack(reject='ambiguous')
        self.exe.write_bytes(image(2, self.load, path_command(0x8000001c, b'@loader_path/../../Frameworks')))
        self.assertNotIn(34, self.pack())

    def test_framework_info_requires_selected_version_and_explicit_grant(self):
        self.pack('--framework-info', reject='physical versioned framework')
        name = b'@rpath/Local.framework/Versions/A/Local'
        target = self.dylib.parent / 'Versions/A/Local'
        target.parent.mkdir(parents=True)
        target.write_bytes(image(6, path_command(13, name)))
        self.exe.write_bytes(image(2, self.rpath, path_command(12, name)))
        self.pack('--framework-info', reject='missing or redirected')
        manifest = target.parent / 'Resources/Info.plist'
        manifest.parent.mkdir()
        manifest.symlink_to(self.app / 'Contents/Info.plist')
        self.pack('--framework-info', reject='missing or redirected')
        manifest.unlink()
        raw = plistlib.dumps({'CFBundleIdentifier': 'test.selected.Metadata'})
        manifest.write_bytes(raw)
        self.assertNotIn(26, self.pack())
        guest = b'/Applications/Fixture.app/Contents/Frameworks/Local.framework/Versions/A/Resources/Info.plist\0'
        self.assertEqual(self.pack('--framework-info')[26], struct.pack('<8sII', b'SPBFILE1', len(guest), len(raw)) + guest + raw)

    def test_no_fallback(self):
        self.exe.write_bytes(image(2, self.load, path_command(0x8000001c, b'/usr/lib')))
        self.assertNotIn(34, self.pack())
        self.exe.write_bytes(image(2, self.load, self.rpath))
        self.dylib.rename(self.dylib.parent.parent / 'Local')
        self.assertNotIn(34, self.pack())

    def test_no_partial_tables(self):
        for bad in [struct.pack('<2I', 12, 0xffffffff), struct.pack('<2I', 0x1, 0),
                    struct.pack('<3I', 0x8000001c, 16, 4) + bytes(4), self.load[:-8] + b'X' * 8]:
            blob = image(2, self.rpath, self.load, bad)
            self.exe.write_bytes(blob)
            records = self.pack()
            self.assertEqual(records[20], blob)  # Guest denial remains testable.
            self.assertNotIn(34, records)

    def test_unsafe_and_ambiguous(self):
        for name in [b'../Local', b'/Local', b'a//b', b'a/./b', b'a\\b', b'C:/x', b'a\nb']:
            self.exe.write_bytes(image(2, path_command(12, b'@rpath/' + name), self.rpath))
            self.pack(reject='invalid bundle dylib component')
        for cmd in [self.rpath, path_command(0x8000001c, b'/usr/lib'), self.load]:
            self.exe.write_bytes(image(2, self.load, self.rpath, cmd))
            self.pack(reject='ambiguous')

    def test_external_link(self):
        foreign = self.root / 'Local'
        self.dylib.rename(foreign)
        self.dylib.symlink_to(foreign)
        self.pack(reject='leaves Frameworks')

    def test_invalid_dylib(self):
        for data in [image(2, path_command(13, self.name)), image(6, path_command(13, b'other')),
                     image(6, path_command(13, self.name), path_command(13, self.name)), self.library[:-1],
                     self.library[:4] + struct.pack('<I', 0x0100000c) + self.library[8:]]:
            self.dylib.write_bytes(data)
            self.pack(reject='MH_DYLIB')

    def test_limits_and_manual_record(self):
        self.dylib.write_bytes(self.library.ljust(512 * 1024, b'\0'))
        self.assertEqual(len(self.pack()[34]), 512 * 1024)
        self.pack(f'34:{self.dylib}', reject='boot kind 34 is generated')
        self.kernel.write_bytes(bytes(1536 * 1024))
        self.pack(reject='heap window')
        subprocess.run(['nasm', '-f', 'bin', Path(__file__).resolve().parents[1] / 'boot/multiboot.asm',
                        '-o', self.kernel], check=True)
        kernel = bytearray(self.kernel.read_bytes().ljust(1536 * 1024, b'\0'))
        self.kernel.write_bytes(kernel)
        self.pack(reject='invalid kernel data boundary')
        for base, size in ((0x1ff000, 8), (0x211001, 8), (0x211000, len(kernel) - 0x111000 + 1)):
            struct.pack_into('<QQ', kernel, 0x1040, base, size)
            self.kernel.write_bytes(kernel)
            self.pack(reject='invalid kernel data boundary')
        struct.pack_into('<QQ', kernel, 0x1040, 0x211000, len(kernel) - 0x111000)
        self.kernel.write_bytes(kernel)
        self.assertEqual(self.pack()[34], self.dylib.read_bytes())
        boot = (self.root / 'boot').read_bytes()
        self.assertGreater(0x100000 + len(boot), 0x300000)
        self.assertEqual(struct.unpack_from('<I', boot, 20)[0], 0x100000 + len(boot))
        for offset in (0, 4, 8, 12, 16, 20, 24, 28):
            altered = bytearray(kernel)
            altered[offset] ^= 1
            self.kernel.write_bytes(altered)
            self.pack(reject='invalid extent-aware Multiboot mapping')
        self.kernel.write_bytes(kernel)
        with self.dylib.open('ab') as f:
            f.write(b'x')
        self.pack(reject='exceeds 512 KiB')


if __name__ == '__main__':
    unittest.main()
