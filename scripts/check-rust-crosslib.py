#!/usr/bin/env python3
"""Run an Inauguration guest with tag and Base64 helpers built from Rust.

The compiler gate requires a single emitted importing wrapper. The loader
fixture assembles that wrapper by hand and proves only Space's binding and
mapping behavior. Neither path demonstrates a Rust-to-Rust external call.
"""
import argparse
from pathlib import Path
import shlex
import shutil
import struct
import subprocess
import sys

from guest_boot import Boot

ROOT = Path(__file__).resolve().parents[1]
GUESTS = ROOT / 'components/guests'
INPUTS = ('b64:Uw==', 'b64:U3A=', 'b64:U3Bh', 'b64:AP8A', 'b64:U!Bh', 'bad:Uw==', 'b64:Uw=')


def symbols(path):
    data = path.read_bytes()
    magic, _, entry, size, ne, exports, ni, imports = struct.unpack_from('<8Q', data)
    assert magic == 0x5343490000000002 and size == len(data), path

    def names(table, count):
        result = []
        for i in range(count):
            name, site = struct.unpack_from('<QQ', data, table + i * 16)
            if table == imports and ni:
                assert data[64 + site:69 + site] == b'\xe8\0\0\0\0'
            result.append(data[name:data.index(b'\0', name)].decode())
        return result

    return entry, names(exports, ne), names(imports, ni)


def assemble_wrapper(front, tag, wrapper):
    """Keep both compiled payloads at their linked addresses in one SCI.

    Bind only the private tag helper. Leave the decoder call for Space.
    """
    data = front.read_bytes()
    helper = tag.read_bytes()
    magic, caps, entry, _, _, exports, _, imports = struct.unpack_from('<8Q', data)
    _, tag_caps, tag_entry, _, _, tag_exports, _, _ = struct.unpack_from('<8Q', helper)
    assert caps == tag_caps == 0 and entry == 0x3A000040 and tag_entry == 0x3A010040
    code = bytearray(data[:exports])
    assert len(code) <= tag_entry - entry + 64
    code.extend(bytes(tag_entry - entry + 64 - len(code)))
    code.extend(helper[64:tag_exports])
    fn = struct.unpack_from('<Q', data, exports + 8)[0]
    offset = struct.unpack_from('<Q', helper, tag_exports + 8)[0]
    calls = dict(zip(symbols(front)[2], (struct.unpack_from('<Q', data, imports + i * 16 + 8)[0]
                                         for i in range(2)), strict=True))
    site = calls['tagged_offset']
    struct.pack_into('<i', code, 65 + site, tag_entry + offset - entry - site - 5)
    table = len(code)
    names = table + 32
    code.extend(struct.pack('<4Q', names, fn, names + len(b'tagged_decode\0'), calls['base64_decode']))
    code.extend(b'tagged_decode\0base64_decode\0')
    struct.pack_into('<8Q', code, 0, magic, caps, entry, len(code), 1, table, 1, table + 16)
    wrapper.write_bytes(code)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--in', dest='compiler', required=True)
    parser.add_argument('--fixture', choices=('compiler', 'loader'), required=True)
    parser.add_argument('--build-dir', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    build, out = args.build_dir.resolve(), args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    shutil.copytree(GUESTS / 'libtagged', out / 'libtagged')
    decoder = build / 'libbase64.sci'
    wrapper = out / 'libtagged.sci'
    reporter = out / 'report.sci'
    guest = out / 'user-tagged.sci'

    def compile_sci(source, entry, base, image):
        command = [args.compiler, 'compile', '--path', str(source), '--entry', entry,
                   '--target', 'native', '--target-triple', 'x86_64-unknown-none',
                   '--emit', 'sci', '--base', base, '--out', str(image)]
        print(shlex.join(command), flush=True)
        result = subprocess.run(command, stderr=subprocess.PIPE, text=True)
        if result.stderr:
            print(result.stderr, end='', file=sys.stderr)
        if image == wrapper and result.returncode and 'missing return value in `base64_decode`' in result.stderr:
            print('Known compiler gap on 0fe1b3e1: expected an SCI import for base64_decode, '
                  'not a local definition. Compiler gate FAILED.', file=sys.stderr)
        result.check_returncode()
        result = symbols(image)
        print(image.name, result, flush=True)
        return result

    assert symbols(decoder) == (0x3C000040, ['base64_decode'], [])
    source = out / 'libtagged/lib.inx'
    if args.fixture == 'compiler':
        print('Compiler gate: require tagged_decode to import base64_decode directly', flush=True)
        manifest = compile_sci(source, 'tagged_decode', '0x3A000000', wrapper)
    else:
        print('Loader only: hand-assembled wrapper, no compiler emission claim', flush=True)
        native, binding = source.read_text().split('extern c fn ', 1)
        source.write_text('extern c fn ' + binding)
        (out / 'front.in').write_text(native + 'fn tagged_offset(address: Int, count: Int) -> Int {}\n')
        front, tag = out / 'front.sci', out / 'tag.sci'
        _, provided, needed = compile_sci(out / 'front.in', 'tagged_decode', '0x3A000000', front)
        assert provided == ['tagged_decode'] and sorted(needed) == ['base64_decode', 'tagged_offset']
        _, provided, needed = compile_sci(source, 'tagged_offset', '0x3A010000', tag)
        assert provided == ['tagged_offset'] and not needed
        assemble_wrapper(front, tag, wrapper)
        manifest = symbols(wrapper)
    entry, exports, imports = manifest
    assert entry == 0x3A000040 and imports == ['base64_decode'], manifest
    assert set(exports) in ({'tagged_decode'}, {'tagged_decode', 'tagged_offset'}), manifest
    # Even the guest's console calls go through the reporter, so no direct
    # import can accidentally supply a missing transitive mapping.
    _, provided, needed = compile_sci(GUESTS / 'tagged-report.in', 'tagged-report', '0x3B000000', reporter)
    assert provided == ['tagged-report'] and set(needed) == {'lib-write', 'lib-write-dec', 'tagged_decode'}
    source = (GUESTS / 'user-chain.in').read_text().split('fn lib-write(', 1)[0]
    source += 'fn tagged-report(input: Int, count: Int) -> Int {}\nfn chain-entry(cap-info: Int) -> Int {\n'
    source += ''.join(f'  tagged-report("{text}", {len(text)})\n' for text in INPUTS)
    (out / 'guest.in').write_text(source + '  return 0\n}\n')
    _, _, imports = compile_sci(out / 'guest.in', 'chain-entry', '0x5E000000', guest)
    assert set(imports) == {'tagged-report'}, imports
    print('PASS Inauguration guest imports only reporter; reporter -> wrapper -> decoder', flush=True)

    (out / 'Cargo.toml').write_text(f'''[package]
name = "tagged-oracle"
version = "0.1.0"
edition = "2021"
[dependencies]
tagged = {{ path = "libtagged" }}
quantum = {{ path = "{GUESTS / 'libbase64'}" }}
''')
    (out / 'src').mkdir()
    (out / 'src/main.rs').write_text('''fn main() {
    for text in std::env::args().skip(1) {
        let offset = tagged::offset(text.as_bytes());
        let value = text.as_bytes().get(offset as usize..).map(quantum::decode).unwrap_or(u32::MAX);
        if value == u32::MAX {
            println!("tagged: {text} -> invalid");
        } else {
            println!("tagged: {text} -> {value}");
        }
    }
}
''')
    expected = subprocess.check_output(['cargo', 'run', '--quiet', '--offline', '--', *INPUTS], cwd=out).splitlines()
    spa = int.from_bytes(b'\x03Spa', 'big')
    assert len(expected) == len(INPUTS) and expected[2] == f'tagged: b64:U3Bh -> {spa}'.encode(), expected

    for present in (True, False):
        name = 'linked' if present else 'missing'
        image = out / (name + '.bin')
        records = [f'7:{build / "libspace.sci"}', f'79:{wrapper}', f'81:{reporter}', f'82:{guest}']
        if present:
            records.insert(1, f'76:{decoder}')
        subprocess.run([sys.executable, ROOT / 'scripts/pack-sci-image.py', build / 'kernel-standard.bin',
                        image, *records], check=True)
        boot = Boot(image, out, name)
        try:
            registered = f'SCI: library registered at 0x000000003a000040, {len(exports)} exports'.encode()
            reported = b'SCI: library registered at 0x000000003b000040, 1 exports'
            bound = b'SCI: bound 1 library imports'
            if present:
                assert boot.log.index(bound) < boot.log.index(registered) < boot.log.index(reported)
                print('PASS wrapper bound before registration', flush=True)
                for _ in range(2):
                    start = boot.command('chain', b'SCI: component returned status 0x0000000000000000')
                    assert boot.lines(start, b'tagged: ') == expected, expected
                print(f'PASS two guest launches match {len(expected)} host Cargo lines', flush=True)
            else:
                assert b'SCI: DENIED unresolved import base64_decode' in boot.log
                assert b'SCI: DENIED unresolved import tagged_decode' in boot.log
                assert registered not in boot.log and reported not in boot.log and bound not in boot.log
                start = boot.command('chain', b'SCI: DENIED unresolved import tagged-report')
                boot.wait(b'space> ', start)
                assert b'SCI: domain ' not in boot.log[start:] and not boot.lines(start, b'tagged: ')
                print('PASS missing decoder leaves wrapper unavailable and guest unmapped', flush=True)
            boot.halt()
        except Exception:
            print(boot.log.decode(errors='replace')[-2500:])
            raise
        finally:
            (out / (name + '.log')).write_bytes(boot.log)
            boot.close()


if __name__ == '__main__':
    main()
