import argparse
from pathlib import Path, PureWindowsPath
import plistlib
import struct
from xml.parsers.expat import ExpatError

SCI_MAGIC = 0x5343490000000001
SCI_MAGIC_V2 = 0x5343490000000002
BOOT_MAGIC = 0x5350414345424F4F
IMAGE_BASE = 0x100000
HANDOFF_OFFSET = 0xF00
IMAGE_LIMIT = 0x300000
EXTENT_MARKER = b'SPBOOTX1'
BUNDLE_FILE_LIMIT = 256 * 1024
BUNDLE_RECORD_LIMIT = 512 * 1024
BUNDLE_FILE_COUNT = 64
BUNDLE_DYLIB_LIMIT = 512 * 1024
LC_LOAD_DYLIB = 0xc
LC_ID_DYLIB = 0xd
LC_RPATH = 0x8000001c
FRAMEWORKS_RPATH = b'@executable_path/../Frameworks'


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


def bundle_file_record(bundle, guest_bundle, info, selection):
    has_nib = 'NSMainNibFile' in info
    if not has_nib and not selection:
        return None
    if len(selection) + has_nib > BUNDLE_FILE_COUNT:
        raise SystemExit(f'bundle selection exceeds {BUNDLE_FILE_COUNT} files')
    resources = bundle / 'Contents/Resources'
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
        path = encode_guest_path(guest_bundle / 'Contents/Resources' / relative)
        candidate = (resources / relative).resolve()
        if not candidate.is_relative_to(resources) or not candidate.is_file():
            raise SystemExit(f'missing, external or nonregular bundle file: {relative!r}')
        with candidate.open('rb') as f:
            payload = f.read(BUNDLE_FILE_LIMIT + 1)
        if len(payload) > BUNDLE_FILE_LIMIT or (relative == nib and not payload):
            raise SystemExit(f'invalid bundle file size: {relative!r}')
        header = struct.pack('<8sII', b'SPBFILE1', len(path), len(payload))
        if len(record) + len(header) + len(path) + len(payload) > BUNDLE_RECORD_LIMIT:
            raise SystemExit(f'bundle record exceeds {BUNDLE_RECORD_LIMIT} bytes')
        record.extend(header + path + payload)
    return record


def macho_paths(blob, filetype):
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
        pos += length
    return paths if pos == end else None


def bundle_dylib(bundle, executable, blob):
    paths = macho_paths(blob, 2)  # MH_EXECUTE
    if paths is None:
        # Leave malformed executables to the guest; never use a partial table to select files.
        return None
    deps = [name for name in paths[LC_LOAD_DYLIB] if name.startswith(b'@rpath/')]
    if not deps or FRAMEWORKS_RPATH not in paths[LC_RPATH]:
        return None
    if len(deps) != 1 or paths[LC_RPATH] != [FRAMEWORKS_RPATH]:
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
    with candidate.open('rb') as f:
        payload = f.read(BUNDLE_DYLIB_LIMIT + 1)
    if len(payload) > BUNDLE_DYLIB_LIMIT:
        raise SystemExit('bundle dylib exceeds 512 KiB')
    library = macho_paths(payload, 6)  # MH_DYLIB
    if library is None or library[LC_ID_DYLIB] != [dependency]:
        raise SystemExit('expected a thin x86_64 MH_DYLIB with matching LC_ID_DYLIB')
    return payload


def darwin_executable(source, selection):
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
    if not manifest.is_relative_to(bundle) or not manifest.is_file():
        raise SystemExit(f'missing or external bundle manifest: {bundle}')
    try:
        info = plistlib.loads(manifest.read_bytes())
    except (plistlib.InvalidFileException, ExpatError, ValueError) as e:
        raise SystemExit(f'invalid bundle manifest: {manifest}') from e
    name = info.get('CFBundleExecutable') if isinstance(info, dict) else None
    check_component(name, 'CFBundleExecutable')
    guest_bundle = Path('/Applications') / basename
    record = executable_path_record(guest_bundle / directory / name)
    path = (bundle / directory / name).resolve()
    if not path.is_relative_to(bundle) or not path.is_file():
        raise SystemExit(f'missing or external bundle executable: {name}')
    files = bundle_file_record(bundle, guest_bundle, info, selection) if directory else None
    blob = path.read_bytes()
    dylib = bundle_dylib(bundle, bundle / directory / name, blob) if directory else None
    return blob, record, files, dylib


def append_record(out, entries, kind, blob):
    if not 32 <= len(blob) <= 0x200000 or len(entries) >= 64:
        raise SystemExit('boot record size or count outside loader bounds')
    off = (len(out) + 4095) & -4096
    out.extend(b"\x00" * (off - len(out)))
    entries.append((kind, IMAGE_BASE + off, len(blob), 0))
    out.extend(blob)


parser = argparse.ArgumentParser(allow_abbrev=False)
parser.add_argument('kernel_path', type=Path)
parser.add_argument('out_path', type=Path)
parser.add_argument('specs', nargs='*', metavar='KIND:SOURCE')
parser.add_argument('--bundle-resource', action='append', default=[], metavar='PATH',
                    help='include one regular file relative to the Mac bundle\'s Contents/Resources')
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
    if data != 0x200000 or not 0 < size <= IMAGE_BASE + len(out) - data:
        raise SystemExit('invalid kernel data boundary')
entries = []
path_record = None
file_record = None
dylib_record = None
for spec in args.specs:
    kind_text, source = spec.split(":", 1)
    kind = int(kind_text, 0)
    if kind in (25, 26, 34):
        raise SystemExit(f'boot kind {kind} is generated from the selected Mach-O')
    if kind == 20:
        if path_record is not None:
            raise SystemExit('duplicate Mach-O executable (boot kind 20)')
        blob, path_record, file_record, dylib_record = darwin_executable(source, args.bundle_resource)
    else:
        blob = Path(source).read_bytes()
    if kind == 20:
        if len(blob) < 32 or blob[:4] not in (b'\xce\xfa\xed\xfe', b'\xcf\xfa\xed\xfe'):
            raise SystemExit(f"expected a thin Mach-O executable: {source}")
    elif kind in (21, 22, 23, 24, 27, 28, 29, 30, 31, 32, 33, 35, 36, 37, 38, 39, 40, 41):
        limit = {32: 256 * 1024, 36: 64 * 1024, 37: 256 * 1024, 38: 64 * 1024, 39: 64 * 1024}.get(kind, 4096)
        if not 4096 <= len(blob) <= limit or len(blob) % 4096 or blob[:8] != b'SPDYLIB1':
            raise SystemExit(f"invalid Darwin user library: {source}")
    elif len(blob) < 32 or struct.unpack_from("<Q", blob)[0] not in (SCI_MAGIC, SCI_MAGIC_V2):
        raise SystemExit(f"invalid SCI: {source}")
    append_record(out, entries, kind, blob)
if args.bundle_resource and file_record is None:
    raise SystemExit('--bundle-resource requires a Mac bundle')
if path_record is not None:
    append_record(out, entries, 25, path_record)
if file_record is not None:
    append_record(out, entries, 26, file_record)
if dylib_record is not None:
    append_record(out, entries, 34, dylib_record)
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
