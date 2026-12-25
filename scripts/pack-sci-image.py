import argparse
from pathlib import Path, PureWindowsPath
import plistlib
import shutil
import struct
import subprocess
import sys
import tempfile
from xml.parsers.expat import ExpatError

SCI_MAGIC = 0x5343490000000001
SCI_MAGIC_V2 = 0x5343490000000002
BOOT_MAGIC = 0x5350414345424F4F
IMAGE_BASE = 0x100000
HANDOFF_OFFSET = 0xF00
IMAGE_LIMIT = 0x300000
EXTENT_MARKER = b'SPBOOTX1'
BOOT_RECORD_LIMIT = 2 * 1024 * 1024
BUNDLE_FILE_COUNT = 64
BUNDLE_DYLIB_LIMIT = 512 * 1024
LC_LOAD_DYLIB = 0xc
LC_ID_DYLIB = 0xd
LC_RPATH = 0x8000001c
FRAMEWORKS_RPATHS = (b'@executable_path/../Frameworks', b'@loader_path/../Frameworks')
DEVELOPER_ID = ('=anchor apple generic and anchor trusted and '
                'certificate 1[field.1.2.840.113635.100.6.2.6] exists and '
                'certificate leaf[field.1.2.840.113635.100.6.1.13] exists')


def check_component(name, field):
    if (not isinstance(name, str) or name in ('', '.', '..') or '/' in name or
            any(ord(c) < 32 or 127 <= ord(c) <= 159 for c in name)):
        raise SystemExit(f'invalid {field}: {name!r}')


def encode_guest_path(guest_path):
    try:
        encoded = str(guest_path).encode('utf-8') + b'\0'
    except UnicodeEncodeError:
        raise SystemExit('guest path is not valid UTF-8')
    if len(encoded) > 1024:
        raise SystemExit('guest path exceeds 1024 bytes including NUL')
    return encoded


def check_string_exports(blob, va):
    body = blob[4096:]
    if not body.startswith(b'STR1'):
        return
    end, = struct.unpack_from('<I', body, 4)
    if not 8 < end <= len(body) or end % 8:
        raise SystemExit('invalid Darwin string directory length')
    off = 8
    while off < end:
        if end - off < 32:
            raise SystemExit('truncated Darwin string export')
        slot, isa, text, n, v = struct.unpack_from('<QQQHH', body, off)
        name = off + 28
        value = name + n + 1
        if (not 4 <= n <= 255 or not 0 < v <= 255 or value + v >= end or
                not body.startswith(b'_NS', name) or body.find(b'\0', name, value) != value - 1 or
                body.find(b'\0', value, value + v + 1) != value + v or
                (slot, isa, text) != (va + off + 8, 0x500021b8, va + value)):
            raise SystemExit('invalid Darwin string export')
        off = (value + v + 8) & -8


def executable_path_record(guest_path):
    return (b'executable_path=' + encode_guest_path(guest_path)).ljust(4096, b'\0')


def main_nib_path(resources, name):
    check_component(name, 'NSMainNibFile')
    stem = name.removesuffix('.nib')
    check_component(stem, 'NSMainNibFile')
    if '\\' in stem:
        raise SystemExit(f'invalid NSMainNibFile: {name!r}')
    for relative in (stem + '.nib', 'Base.lproj/' + stem + '.nib'):
        candidate = resources / relative
        if candidate.exists() or candidate.is_symlink():
            return relative
    raise SystemExit(f'missing bundle nib: {name}')


def bundle_file_record(bundle, guest_bundle, info, manifest_bytes, selection, flat, framework_row, helpers, lsof,
                       executable_file):
    selection = [*selection, *helpers]
    has_nib = not flat and 'NSMainNibFile' in info
    count = len(selection) + (2 if has_nib else 0) + bool(framework_row) + bool(lsof) + bool(executable_file)
    if count > BUNDLE_FILE_COUNT:
        raise SystemExit(f'bundle selection exceeds {BUNDLE_FILE_COUNT} files')
    extra = framework_row
    if lsof:
        if lsof.is_symlink() or not lsof.is_file() or lsof.stat().st_size != 4096:
            raise SystemExit('expected a direct single-page Darwin lsof helper')
        payload = lsof.read_bytes()
        if not payload.startswith(struct.pack('<III', 0xfeedfacf, 0x1000007, 3)):
            raise SystemExit('expected an x86_64 Mach-O lsof helper')
        path = encode_guest_path('/usr/sbin/lsof')
        extra += struct.pack('<8sII', b'SPBINFO1', len(path), len(payload)) + path + payload
    if executable_file:
        guest_path, payload = executable_file
        path = encode_guest_path(guest_path)
        if len(extra) + 16 + len(path) + len(payload) > BOOT_RECORD_LIMIT:
            raise SystemExit(f'bundle record exceeds {BOOT_RECORD_LIMIT} bytes')
        extra += struct.pack('<8sII', b'SPBFILE1', len(path), len(payload)) + path + payload
    if not has_nib and not selection:
        return extra or None
    relative_root = '' if flat else 'Contents/Resources'
    resources = bundle / relative_root
    if resources.resolve() != resources or not resources.is_dir():
        raise SystemExit(f'missing or redirected bundle Resources: {resources}')
    nib = main_nib_path(resources, info['NSMainNibFile']) if has_nib else None
    record = bytearray()
    seen = set()
    for relative in ([nib] if has_nib else []) + selection:
        for part in relative.split('/'):
            check_component(part, 'bundle resource path component')
        if '\\' in relative or PureWindowsPath(relative).is_absolute():
            raise SystemExit(f'invalid bundle resource path: {relative!r}')
        if relative in seen:
            raise SystemExit(f'duplicate bundle resource path: {relative!r}')
        seen.add(relative)
        path = encode_guest_path(guest_bundle / relative_root / relative)
        candidate = (resources / relative).resolve()
        if not candidate.is_relative_to(resources) or not candidate.is_file():
            raise SystemExit(f'missing, external or nonregular bundle file: {relative!r}')
        if relative in helpers and candidate != resources / relative:
            raise SystemExit(f'redirected bundle helper: {relative!r}')
        if flat and (candidate != resources / relative or
                     any(candidate.samefile(bundle / name) for name in ('Info.plist', info['CFBundleExecutable']))):
            raise SystemExit(f'flat resource must be a direct selection, not metadata, executable or symlink: {relative!r}')
        remaining = BOOT_RECORD_LIMIT - len(record) - 16 - len(path)
        if remaining < 0:
            raise SystemExit(f'bundle record exceeds {BOOT_RECORD_LIMIT} bytes')
        with candidate.open('rb') as f:
            payload = f.read(remaining + 1)
        if len(payload) > remaining:
            raise SystemExit(f'bundle record exceeds {BOOT_RECORD_LIMIT} bytes')
        if relative == nib and not payload:
            raise SystemExit(f'invalid bundle file size: {relative!r}')
        tag = b'SPBEXEC1' if relative in helpers else b'SPBFILE1'
        header = struct.pack('<8sII', tag, len(path), len(payload))
        record.extend(header + path + payload)
    if len(record) + len(extra) > BOOT_RECORD_LIMIT:
        raise SystemExit(f'bundle record exceeds {BOOT_RECORD_LIMIT} bytes')
    record.extend(extra)
    if has_nib:
        path = encode_guest_path(guest_bundle / 'Contents/Info.plist')
        if len(record) + 16 + len(path) + len(manifest_bytes) > BOOT_RECORD_LIMIT:
            raise SystemExit(f'bundle record exceeds {BOOT_RECORD_LIMIT} bytes')
        record.extend(struct.pack('<8sII', b'SPBFILE1', len(path), len(manifest_bytes)))
        record.extend(path)
        record.extend(manifest_bytes)
    return record


def macho_paths(blob, filetype, require_signature=False):
    """Return only path commands from a completely framed thin x86_64 command table."""
    if len(blob) < 32:
        return None
    magic, cpu, _, kind, count, size = struct.unpack_from('<6I', blob)
    if (magic, cpu, kind) != (0xfeedfacf, 0x01000007, filetype):
        return None
    end = 32 + size
    if end > len(blob) or count > size // 8 or end > IMAGE_LIMIT - IMAGE_BASE:
        return None
    paths = {LC_LOAD_DYLIB: [], LC_ID_DYLIB: [], LC_RPATH: []}
    signed = False
    pos = 32
    for _ in range(count):
        if pos + 8 > end:
            return None
        cmd, length = struct.unpack_from('<II', blob, pos)
        if length < 8 or length % 8 or pos + length > end:
            return None
        if cmd in paths:
            header = 12 if cmd == LC_RPATH else 24
            if length <= header:
                return None
            offset, = struct.unpack_from('<I', blob, pos + 8)
            if not header <= offset < length:
                return None
            nul = blob.find(b'\0', pos + offset, pos + length)
            if nul <= pos + offset or any(blob[nul + 1:pos + length]):
                return None
            paths[cmd].append(blob[pos + offset:nul])
        elif require_signature and cmd == 0x1d:  # LC_CODE_SIGNATURE, never a detached signature
            if signed or length != 16:
                return None
            start, size = struct.unpack_from('<II', blob, pos + 8)
            if start < end or not size or start + size != len(blob):
                return None
            signed = True
        pos += length
    return paths if pos == end and (signed or not require_signature) else None


def codesign(path, *options, requirement=DEVELOPER_ID):
    try:
        subprocess.run(['/usr/bin/codesign', '--verify', '--strict', '--all-architectures',
                        '-R', requirement, *options, path], check=True)
    except (OSError, subprocess.CalledProcessError) as e:
        raise SystemExit(f'Developer ID verification failed for {path}: {e}') from e


def verify_framework(bundle, parts, candidate):
    framework = bundle / 'Contents/Frameworks' / parts[0]
    if (framework.suffix != '.framework' or framework.resolve() != framework or
            not candidate.is_relative_to(framework) or parts[-1] != framework.stem):
        raise SystemExit('selected dylib is not its named framework executable')
    physical = candidate.relative_to(framework).parts
    version = []
    if len(physical) == 3 and physical[0] == 'Versions' and physical[2] == framework.stem:
        version = [f'--bundle-version={physical[1]}']
        permitted = [physical]
        current = framework / 'Versions/Current'
        if current.is_symlink() and current.readlink() == Path(physical[1]):
            permitted.append(('Versions', 'Current', framework.stem))
        alias = framework / framework.stem
        if alias.is_symlink() and alias.readlink().parts in permitted:
            permitted.append((framework.stem,))
        if tuple(parts[1:]) not in permitted:
            raise SystemExit('redirected framework version')
    elif physical != (framework.stem,) or len(parts) != 2 or (framework / 'Versions').exists():
        raise SystemExit('selected dylib is not its named framework executable')

    # Deep verification covers the outer app's nested-code seal. Bind the selected
    # version to that seal too: it need not be the version named by Current.
    envelope = bundle / 'Contents/_CodeSignature/CodeResources'
    try:
        seal = plistlib.loads(envelope.read_bytes())['files2']['Frameworks/' + parts[0]]['cdhash']
    except (OSError, KeyError, TypeError, plistlib.InvalidFileException, ExpatError, ValueError) as e:
        raise SystemExit('missing nested framework code seal') from e
    if not isinstance(seal, bytes) or len(seal) != 20:
        raise SystemExit('invalid nested framework code seal')
    requirement = DEVELOPER_ID + f' and cdhash H"{seal.hex()}"'
    codesign(framework, *version, requirement=requirement)
    codesign(candidate, requirement=requirement)


def bundle_dylib(bundle, executable, blob, verified, info_guest_root):
    paths = macho_paths(blob, 2, require_signature=verified)  # MH_EXECUTE
    if paths is None:
        # Leave malformed executables to the guest; never use a partial table to select files.
        return None
    deps = [name for name in paths[LC_LOAD_DYLIB] if name.startswith(b'@rpath/')]
    if not deps or not any(path in FRAMEWORKS_RPATHS for path in paths[LC_RPATH]):
        return None
    if len(deps) != 1 or len(paths[LC_RPATH]) != 1:
        raise SystemExit('ambiguous bundle dylib dependency or run path')
    dependency, = deps
    if len(dependency) >= 1024:
        raise SystemExit('bundle dylib install name exceeds path limit')
    try:
        parts = dependency[len(b'@rpath/'):].decode('utf-8').split('/')
    except UnicodeDecodeError:
        raise SystemExit('bundle dylib install name is not valid UTF-8')
    for part in parts:
        check_component(part, 'bundle dylib component')
        if '\\' in part or PureWindowsPath(part).drive:
            raise SystemExit(f'invalid bundle dylib component: {part!r}')

    root = bundle / 'Contents/Frameworks'
    if executable.resolve() != executable or root.resolve() != root:
        raise SystemExit('redirected bundle executable or Frameworks directory')
    candidate = root
    try:
        for part in parts:
            candidate = (candidate / part).resolve(strict=True)
            if not candidate.is_relative_to(root):
                raise SystemExit('bundle dylib leaves Frameworks directory')
    except FileNotFoundError:
        return None  # No basename search, alternate version, or host fallback.
    except (OSError, RuntimeError) as e:
        raise SystemExit(f'invalid bundle dylib path: {e}') from e
    if not candidate.is_file():
        raise SystemExit('bundle dylib must be a regular file')
    if verified:
        verify_framework(bundle, parts, candidate)
    with candidate.open('rb') as f:
        payload = f.read(BUNDLE_DYLIB_LIMIT + 1)
    if len(payload) > BUNDLE_DYLIB_LIMIT:
        raise SystemExit('bundle dylib exceeds 512 KiB')
    library = macho_paths(payload, 6, require_signature=verified)  # MH_DYLIB
    if library is None or library[LC_ID_DYLIB] != [dependency]:
        raise SystemExit('expected a thin x86_64 MH_DYLIB with matching LC_ID_DYLIB')
    info_row = b''
    if info_guest_root is not None:
        # No sibling search, Current fallback or redirection to a different manifest.
        if (len(parts) != 4 or parts[0] != parts[3] + '.framework' or parts[1] != 'Versions' or
                candidate != root.joinpath(*parts)):
            raise SystemExit('--framework-info requires a physical versioned framework executable')
        manifest = candidate.parent / 'Resources/Info.plist'
        if manifest.resolve() != manifest or not manifest.is_file():
            raise SystemExit('missing or redirected selected framework Info.plist')
        guest = encode_guest_path(info_guest_root / manifest.relative_to(bundle))
        with manifest.open('rb') as f:
            data = f.read(BOOT_RECORD_LIMIT + 1)
        if len(data) + 16 + len(guest) > BOOT_RECORD_LIMIT:
            raise SystemExit('framework Info.plist exceeds record bounds')
        info_row = struct.pack('<8sII', b'SPBFILE1', len(guest), len(data)) + guest + data
    return payload, info_row


def darwin_executable(source, selection, framework_info=False, verified=False, helpers=(), lsof=None,
                      executable_file=False):
    path = Path(source)
    basename = source.rstrip('/').rsplit('/', 1)[-1]
    check_component(basename, 'executable or bundle basename')
    if not path.is_dir():
        return path.read_bytes(), executable_path_record(Path('/') / basename), None, None

    bundle = path.resolve()
    layouts = [(bundle / 'Contents/Info.plist', 'Contents/MacOS'),
               (bundle / 'Info.plist', '')]
    manifests = [(p.resolve(), d) for p, d in layouts if p.exists() or p.is_symlink()]
    if len(manifests) != 1:
        raise SystemExit(f'missing, ambiguous or external bundle manifest: {bundle}')
    manifest, directory = manifests[0]
    if executable_file and (not directory or path.suffix != '.app'):
        raise SystemExit('--bundle-executable-file requires a macOS .app directory')
    if not manifest.is_relative_to(bundle) or not manifest.is_file():
        raise SystemExit(f'missing or external bundle manifest: {bundle}')
    manifest_bytes = manifest.read_bytes()
    try:
        info = plistlib.loads(manifest_bytes)
    except (plistlib.InvalidFileException, ExpatError, ValueError) as e:
        raise SystemExit(f'invalid bundle manifest: {manifest}') from e
    name = info.get('CFBundleExecutable') if isinstance(info, dict) else None
    check_component(name, 'CFBundleExecutable')
    guest_bundle = Path('/Applications') / basename
    guest_path = guest_bundle / directory / name
    record = executable_path_record(guest_path)
    path = (bundle / directory / name).resolve()
    if not path.is_relative_to(bundle) or not path.is_file():
        raise SystemExit(f'missing or external bundle executable: {name}')
    if executable_file and path != bundle / directory / name:
        raise SystemExit('redirected bundle executable')
    blob = path.read_bytes()
    if lsof and not directory:
        raise SystemExit('--darwin-lsof requires a Mac bundle')
    if (helpers or lsof) and directory:
        if not blob.startswith(struct.pack('<II', 0xfeedfacf, 0x1000007)):
            raise SystemExit('Mac bundle helpers require an x86_64 parent')
    elif helpers:
        if not blob.startswith(struct.pack('<II', 0xfeedface, 12)):
            raise SystemExit('--bundle-helper requires a flat ARM bundle')
        for helper in helpers:
            if '/' in helper and helper != 'Guest/bin/sh':
                raise SystemExit(f'unsupported ARM helper path: {helper!r}')
    selected = bundle_dylib(bundle, bundle / directory / name, blob, verified,
                            guest_bundle if framework_info else None) if directory else None
    dylib, info_row = selected or (None, b'')
    files = bundle_file_record(bundle, guest_bundle, info, manifest_bytes, selection, flat=not directory,
                               framework_row=info_row, helpers=helpers, lsof=lsof,
                               executable_file=(guest_path, blob) if executable_file else None)
    return blob, record, files, dylib


def verified_app(source, selection, framework_info=False, lsof=None, executable_file=False):
    app = Path(source)
    if app.suffix != '.app' or not app.is_dir() or app.is_symlink():
        raise SystemExit('--verify-developer-id requires a macOS .app directory')
    if sys.platform != 'darwin':
        raise SystemExit('--verify-developer-id requires macOS /usr/bin/codesign')
    with tempfile.TemporaryDirectory() as tmp:
        snapshot = Path(tmp).resolve() / app.name
        shutil.copytree(app, snapshot, symlinks=True)
        for link in snapshot.rglob('*'):
            if link.is_symlink():
                target = link.readlink()
                if target.is_absolute():
                    raise SystemExit(f'absolute symlink in snapshot: {link}')
                directory = link.parent
                for part in target.parts:
                    directory = (directory / part).resolve(strict=True)
                    if not directory.is_relative_to(snapshot):
                        raise SystemExit(f'symlink leaves snapshot: {link}')
        codesign(snapshot, '--deep')
        # The operator supplies the system helper separately from the signed app.
        if lsof and lsof.resolve().is_relative_to(app.resolve()):
            raise SystemExit('Darwin lsof must be external to the verified app')
        return darwin_executable(str(snapshot), selection, framework_info, verified=True, lsof=lsof,
                                 executable_file=executable_file)


def append_record(out, entries, kind, blob, flags=0):
    if not 32 <= len(blob) <= BOOT_RECORD_LIMIT or len(entries) >= 64:
        raise SystemExit('boot record size or count outside loader bounds')
    off = (len(out) + 4095) & -4096
    out.extend(b"\x00" * (off - len(out)))
    entries.append((kind, IMAGE_BASE + off, len(blob), flags))
    out.extend(blob)


parser = argparse.ArgumentParser(allow_abbrev=False)
parser.add_argument('kernel_path', type=Path)
parser.add_argument('out_path', type=Path)
parser.add_argument('specs', nargs='*', metavar='KIND:SOURCE')
parser.add_argument('--bundle-resource', action='append', default=[], metavar='PATH',
                    help='select one file relative to Mac Contents/Resources or the flat iPhone bundle root')
parser.add_argument('--bundle-executable-file', action='store_true',
                    help='expose the Mac .app main executable as a read-only file at its guest path')
parser.add_argument('--bundle-helper', action='append', default=[], metavar='PATH',
                    help='select an executable helper under Mac Resources or a flat ARM bundle')
parser.add_argument('--darwin-lsof', type=Path, metavar='IMAGE',
                    help='grant a guest /usr/sbin/lsof helper access to parent file names and modes')
parser.add_argument('--framework-info', action='store_true',
                    help='include Resources/Info.plist of the selected physical versioned framework')
parser.add_argument('--verify-developer-id', action='store_true',
                    help='on macOS, require Developer ID signatures on the selected app and bundled framework')
args = parser.parse_intermixed_args()
out = bytearray(args.kernel_path.read_bytes())
if len(out) < 4096:
    raise SystemExit('kernel has no complete trampoline')
extended = out[HANDOFF_OFFSET + 8:HANDOFF_OFFSET + 16] == EXTENT_MARKER
if extended:
    magic, flags, checksum, header, load, end, bss, entry = struct.unpack_from('<8I', out)
    if (magic != 0x1badb002 or flags != 0x10800 or (magic + flags + checksum) & 0xffffffff
            or header != IMAGE_BASE or load != IMAGE_BASE or bss != 0 or entry != IMAGE_BASE + 32
            or end not in (0, IMAGE_BASE + len(out))):
        raise SystemExit('invalid extent-aware Multiboot mapping')
    if len(out) < 0x1050:
        raise SystemExit('missing kernel data boundary')
    data, size = struct.unpack_from('<2Q', out, 0x1040)
    if data < 0x200000 or data % 4096 or not 0 < size <= min(1 << 32, IMAGE_BASE + len(out)) - data:
        raise SystemExit('invalid kernel data boundary')
entries = []
path_record = None
file_record = None
dylib_record = None
foundation_xml = None
xml_marker = None
for spec in args.specs:
    kind_text, source = spec.split(":", 1)
    kind = int(kind_text, 0)
    if kind in (25, 26, 34):
        raise SystemExit(f'boot kind {kind} is generated from the selected Mach-O')
    if kind == 20:
        if path_record is not None:
            raise SystemExit('duplicate Mach-O executable (boot kind 20)')
        if args.verify_developer_id:
            if args.bundle_helper:
                raise SystemExit('--bundle-helper is unsupported with --verify-developer-id')
            selected = verified_app(source, args.bundle_resource, args.framework_info, args.darwin_lsof,
                                    executable_file=args.bundle_executable_file)
        else:
            selected = darwin_executable(source, args.bundle_resource, args.framework_info,
                                         helpers=args.bundle_helper, lsof=args.darwin_lsof,
                                         executable_file=args.bundle_executable_file)
        blob, path_record, file_record, dylib_record = selected
    elif kind == 67:
        from inuit_payload import validate_boot_record

        if any(entry[0] == kind for entry in entries):
            raise SystemExit('duplicate Inuit boot record')
        with Path(source).open('rb') as stream:
            blob = stream.read(BOOT_RECORD_LIMIT + 1)
        try:
            validate_boot_record(blob)
        except (ValueError, OSError) as error:
            raise SystemExit(f'{source}: {error}') from error
        append_record(out, entries, kind, blob)
        continue
    else:
        blob = Path(source).read_bytes()
    if kind == 20:
        if len(blob) < 32 or blob[:4] not in (b'\xce\xfa\xed\xfe', b'\xcf\xfa\xed\xfe'):
            raise SystemExit(f"expected a thin Mach-O executable: {source}")
    elif kind in (47, 48):
        if any(entry[0] == kind for entry in entries):
            raise SystemExit(f'duplicate Windows record {kind}')
        if kind == 47 and (len(blob) < 64 or not blob.startswith(b'MZ')):
            raise SystemExit('expected a Windows executable')
        if kind == 48 and (len(blob) != 4096 or not blob.startswith(b'WCON0003')):
            raise SystemExit('expected a Win64 stdio adapter page')
    elif kind == 46:
        if any(entry[0] == kind for entry in entries):
            raise SystemExit('duplicate Linux executable')
        if (len(blob) < 64 or blob[:8] != b'\x7fELF\x02\x01\x01\0' or
                struct.unpack_from('<HHI', blob, 16) != (2, 62, 1)):
            raise SystemExit(f'expected an x86_64 ELF executable: {source}')
    elif kind == 45:
        if any(entry[0] == kind for entry in entries):
            raise SystemExit('duplicate Darwin ARM translator')
        if not blob.startswith(b'SPARMv1\0') or macho_paths(blob[8:], 2) is None:
            raise SystemExit(f'expected SPARMv1 x86_64 Mach-O translator: {source}')
    elif kind in (21, 22, 23, 24, 27, 28, 29, 30, 31, 32, 33, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44):
        extended_appkit = kind == 27 and blob[4060:4064] == b'AKT4'
        limit = {21: 64 * 1024, 23: 17 * 4096, 24: 64 * 1024, 27: (39 if extended_appkit else 17) * 4096, 29: 64 * 1024, 30: 8192, 32: 256 * 1024, 36: 64 * 1024, 37: 256 * 1024, 38: 64 * 1024, 39: 64 * 1024, 42: 64 * 1024, 43: 128 * 1024, 44: 256 * 1024}.get(kind, 4096)
        if not 4096 <= len(blob) <= limit or len(blob) % 4096 or blob[:8] != b'SPDYLIB1':
            raise SystemExit(f"invalid Darwin user library: {source}")
        if kind == 23:
            check_string_exports(blob, 0x500e0000)
        if kind == 21:
            entry, count, name, target = struct.unpack_from('<4I', blob, 8)
            wide_system = blob[4088:4092] == b'SYS2'
            rune = count != 0 and (wide_system or target in (4096, 8192))
            if (wide_system != (len(blob) > 12288) or entry >= 4096 or count > (160 if wide_system else 128) or len(blob) != (target + 4096 if rune else 4096) or
                    rune and (not 16 + count * 8 <= name <= 4076 or
                              blob[name:name+20] != b'__DefaultRuneLocale\0' or blob[target:target+8] != b'RuneMagA')):
                raise SystemExit(f"invalid libSystem startup or rune locale: {source}")
            queues = [addr for off, addr in struct.iter_unpack('<II', blob[16:16 + 8 * count])
                      if blob[:4096].startswith(b'_dispatch_get_global_queue\0', off)]
            marked = blob[4092:4096] == b'GCD2'
            heap = blob[4084:4088]
            if heap.startswith(b'HEP') and (heap != b'HEP1' or not marked or not wide_system):
                raise SystemExit(f"invalid libSystem heap ABI: {source}")
            graphical_heap = blob[4080:4084]
            if graphical_heap.startswith(b'GHP') and (graphical_heap != b'GHP1' or heap != b'HEP1'):
                raise SystemExit(f"invalid libSystem graphical heap ABI: {source}")
            if (marked and (len(blob) < 12288 or len(queues) != 1 or queues[0] >= 4092)
                    or not marked and (queues or wide_system)):
                raise SystemExit(f"invalid libSystem worker ABI: {source}")
        if kind == 23:
            if foundation_xml is not None:
                raise SystemExit('duplicate Foundation provider')
            foundation_xml = blob[988:992]
            if foundation_xml.startswith(b'XFD') and foundation_xml not in (b'XFD1', b'XFD2'):
                raise SystemExit(f"invalid Foundation XML dependency: {source}")
            marker = blob[4092:4096]
            required = 8192 if marker == b'FND2' else 4096
            if marker == b'FND3':
                required, = struct.unpack_from('<I', blob, 4088)
            if len(blob) != required or (marker == b'FND3' and required < 8192):
                raise SystemExit(f"wrong Foundation image size: {source}")
            tag = blob[0x3d0:0x3d4]
            if foundation_xml == b'FWP1' and tag not in (b'FEX2', b'FEX3'):
                raise SystemExit(f"invalid plain Foundation worker layout: {source}")
            if blob[1972:1976] == b'FXW1' and (foundation_xml != b'XFD2' or tag != b'FEX3'):
                raise SystemExit(f"invalid XML Foundation worker layout: {source}")
            if tag.startswith(b'FEX'):
                primary, = struct.unpack_from('<I', blob, 12)
                offset, extra = struct.unpack_from('<II', blob, 0x3d4)
                start, end = (4096, len(blob)) if tag == b'FEX3' else (16 + 8 * primary, 4088)
                if (tag not in (b'FEX1', b'FEX2', b'FEX3') or marker != b'FND3' or offset % 8 or offset < start or
                        not 0 < extra <= 128 - primary or offset + 8 * extra > end):
                    raise SystemExit(f"invalid Foundation metaclass directory: {source}")
                if tag != b'FEX1':
                    for row in range(offset, offset + 8 * extra, 8):
                        name, target = struct.unpack_from('<II', blob, row)
                        if (not blob.startswith(b'_OBJC_METACLASS_$_', name) or
                                blob.find(b'\0', name + 18, name + 256) <= name + 18 or
                                target % 8 or target > 4096 - 40):
                            raise SystemExit(f"invalid Foundation metaclass row: {source}")
        if kind == 24:
            features, = struct.unpack_from('<I', blob, 4092)
            required = 8192 if features & (1 << 12) else 4096
            sized_objc = features & (1 << 13)
            if features & (1 << 14) and not sized_objc:
                raise SystemExit(f"worker-capable libobjc requires sized body: {source}")
            if sized_objc and required == 8192:
                required, = struct.unpack_from('<I', blob, 4088)
            if len(blob) != required or (sized_objc and required < 12288):
                raise SystemExit(f"wrong libobjc image size: {source}")
        if kind == 27:
            body_va = 0x50182000 if extended_appkit else 0x500f0000
            check_string_exports(blob, body_va)
            split = extended_appkit or blob[4060:4064] in (b'AKT2', b'AKT3')
            required = struct.unpack_from('<I', blob, 4056)[0] if split else 4096
            if len(blob) != required or (split and required < 8192):
                raise SystemExit(f"wrong AppKit image size: {source}")
            if blob[4064:4068] == b'ACX1':
                body = blob[4096:]
                pos, count = struct.unpack_from('<II', blob, 4068)
                if pos % 8 or not 0 < count <= 128 or pos + 8 * count > len(body):
                    raise SystemExit('invalid AppKit class directory')
                for name, target in struct.iter_unpack('<II', body[pos:pos + 8 * count]):
                    end = body.find(b'\0', name, name + 256)
                    prefix = next((p for p in (b'_OBJC_CLASS_$_', b'_OBJC_METACLASS_$_')
                                   if body.startswith(p, name) and end > name + len(p)), None)
                    if (end < 0 or not prefix or
                            target % 8 or target + 40 > len(body)):
                        raise SystemExit('invalid AppKit class export')
                    ro = struct.unpack_from('<Q', body, target + 32)[0] - body_va
                    if not 0 <= ro <= len(body) - 72 or ro % 8 or body[ro] & 1 != (len(prefix) == 18):
                        raise SystemExit('invalid AppKit class metadata')
                    cname = struct.unpack_from('<Q', body, ro + 24)[0] - body_va
                    if cname < 0 or not body.startswith(body[name + len(prefix):end + 1], cname):
                        raise SystemExit('mismatched AppKit class name')
        if kind == 29:
            if blob[4092:4096] == b'CFR2':
                if len(blob) < 8192 or len(blob) != struct.unpack_from('<I', blob, 4088)[0]:
                    raise SystemExit(f"wrong CoreFoundation image size: {source}")
            elif blob[4080:4084] == b'CFW1':
                raise SystemExit(f"invalid CoreFoundation worker layout: {source}")
        if kind == 30 and ((blob[0x128:0x12c] == b'HOT1') != (len(blob) == 8192) or
                           len(blob) == 8192 and struct.unpack_from('<I', blob, 12)[0] != 22):
            raise SystemExit(f"invalid Carbon hotkey body: {source}")
        worker_tag = {36: b'BZR1', 37: b'XAR1', 38: b'SUM1', 39: b'SCW1', 42: b'SUM1'}.get(kind)
        if blob[4092:4096] == worker_tag or (kind == 32 and blob[4092:4096] in (b'JSC1', b'JSC2')):
            if len(blob) < 8192 or len(blob) != struct.unpack_from('<I', blob, 4088)[0]:
                raise SystemExit(f"wrong worker provider image size (kind {kind}): {source}")
        if kind == 43:
            if xml_marker is not None:
                raise SystemExit('duplicate Foundation XML parser')
            xml_marker = blob[4092:4096]
            symbol = {b'XML1': b'_space_xml_parse_v1\0', b'XML2': b'_space_xml_parse_v2\0'}.get(xml_marker)
            start, count, name, entry = struct.unpack_from('<4I', blob, 8)
            if (len(blob) < 8192 or struct.unpack_from('<I', blob, 4088)[0] != len(blob) or
                    start >= 4096 or count != 1 or name > 4068 or symbol is None or
                    not blob.startswith(symbol, name) or entry >= 4088):
                raise SystemExit(f"invalid Foundation XML parser: {source}")
        if kind == 44 and (len(blob) < 8192 or blob[4092:4096] not in (b'UNW1', b'UNW2') or
                           struct.unpack_from('<I', blob, 4088)[0] != len(blob)):
            raise SystemExit(f"invalid Darwin unwinder: {source}")
    elif len(blob) < 32 or struct.unpack_from("<Q", blob)[0] not in (SCI_MAGIC, SCI_MAGIC_V2):
        raise SystemExit(f"invalid SCI: {source}")
    append_record(out, entries, kind, blob)
if (xml_marker is not None and foundation_xml in (b'XFD1', b'XFD2')
        and xml_marker[-1] != foundation_xml[-1]):
    raise SystemExit('incompatible Foundation XML parser')
if args.verify_developer_id and dylib_record is None:
    raise SystemExit('--verify-developer-id requires a selected bundled framework')
if args.framework_info and dylib_record is None:
    raise SystemExit('--framework-info requires a selected bundled framework')
if args.bundle_executable_file and file_record is None:
    raise SystemExit('--bundle-executable-file requires a macOS .app directory')
if args.bundle_resource and file_record is None:
    raise SystemExit('--bundle-resource requires a bundle')
if args.bundle_helper and file_record is None:
    raise SystemExit('--bundle-helper requires a bundle')
if args.darwin_lsof and file_record is None:
    raise SystemExit('--darwin-lsof requires a Mac bundle')
if path_record is not None:
    append_record(out, entries, 25, path_record)
if file_record is not None:
    append_record(out, entries, 26, file_record)
if dylib_record is not None:
    append_record(out, entries, 34, dylib_record, int(args.verify_developer_id))
table_off = (len(out) + 4095) & -4096
out += b"\x00" * (table_off - len(out))
table_phys = IMAGE_BASE + table_off
out += struct.pack("<QQ", BOOT_MAGIC, len(entries))
for entry in entries:
    out += struct.pack("<QQQQ", *entry)
end = IMAGE_BASE + len(out)
if extended:
    if end > 0xffffffff:
        raise SystemExit('boot image exceeds Multiboot address space')
    struct.pack_into('<I', out, 20, end)
elif end > IMAGE_LIMIT:
    raise SystemExit("boot image overlaps the kernel heap window")
struct.pack_into("<Q", out, HANDOFF_OFFSET, table_phys)
args.out_path.write_bytes(out)
for kind, phys, size, _ in entries:
    print(f"  boot kind {kind} at physical 0x{phys:x} ({size} bytes)")
print(f"  boot image table at physical 0x{table_phys:x}")
print(f"  {args.out_path}: {len(out)} bytes")
