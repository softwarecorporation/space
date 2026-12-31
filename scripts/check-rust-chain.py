#!/usr/bin/env python3
"""Run the crate chain guest in QEMU.

The wrapper crate in libchain calls the Base64 decoder crate through its own
calls, and the Inauguration compiler links both into one shared library. The
guest asks it for the integer that each Base64 text encodes, passing each text's
own length, and the guest's lines must equal the lines of a host Cargo build of
the same wrapper crate. The library the compiler builds for the image must hold
a call from the wrapper's function to the decoder crate's function, so the
output cannot come from a copy of the decoder's code inside the wrapper.
Without the chain library the guest must be refused before a domain is mapped.
The chain needs no other shared library, so the guest must also run in an image
that lacks the Base64 shared library.
"""
import argparse
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys

from guest_boot import Boot, boot_kinds

ROOT = Path(__file__).resolve().parents[1]
ORACLE = ROOT / 'components/guests/chain-oracle/Cargo.toml'
LIBSPACE_KIND = 7
LIBRARY_KIND = 81
GUEST_KIND = 82
EXPECTED = [b'chain:  -> not a 32-bit word',
            b'chain: AAAAKg== -> 42',
            b'chain: AAAQLw== -> 4143',
            b'chain: /8AAAA== -> 4290772992',
            b'chain: AP//AA== -> 16776960',
            b'chain: U3BhAA== -> 1399873792',
            b'chain: AAAAKg= -> not a 32-bit word',
            b'chain: U!BhAA== -> not a 32-bit word',
            b'chain: AAAAKh== -> not a 32-bit word',
            b'chain: AAAAAAAA -> not a 32-bit word']
# Rust names each of the two crates' functions by its path. The legacy scheme
# ends the path with `17h` and a 16-digit disambiguator. The v0 scheme starts it
# with `_RNvCs` and a base62 crate hash; rustc 1.98 and 1.101 name by v0.
LEGACY_END = rb'17h[0-9a-f]{16}E'
V0_START = rb'_RNvCs[0-9A-Za-z]+_'
DECODER_SYMBOL = re.compile(
    rb'(?:_ZN6quantum7decode' + LEGACY_END + rb'|' + V0_START + rb'7quantum6decode)')
WRAPPER_SYMBOL = re.compile(
    rb'(?:_ZN5chain9decode_u32' + LEGACY_END + rb'|' + V0_START + rb'5chain10decode_u32)')
# How a Rust symbol starts in either scheme.
RUST_SYMBOL_START = (b'_ZN', b'_RN')


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def sci_table(path):
    """The export names and the number of import records of an SCI v2 image."""
    data = path.read_bytes()
    magic, _flags, _entry, _size, export_count, export_offset, import_count, _import_offset = struct.unpack_from('<8Q', data, 0)
    if magic != 0x5343490000000002:
        raise RuntimeError(f'{path.name}: not an SCI v2 image')
    exports = set()
    for index in range(export_count):
        name_offset, _code = struct.unpack_from('<2Q', data, export_offset + index * 16)
        exports.add(data[name_offset:data.index(b'\0', name_offset)].decode())
    return exports, import_count


def symbols(archive):
    """The symbol listing of an archive and the first tool here that can read
    it, as `tool, listing`. Raise with the answer of each tool when no listing
    holds a Rust symbol."""
    tried, readable = [], None
    for tool in ('x86_64-linux-gnu-nm', 'llvm-nm', 'nm'):
        try:
            result = subprocess.run([tool, str(archive)], stdout=subprocess.PIPE,
                                    stderr=subprocess.DEVNULL, timeout=120)
        except OSError:
            tried.append(f'{tool} is not installed')
            continue
        tried.append(f'{tool} exited {result.returncode} with {len(result.stdout)} bytes')
        if result.returncode != 0:
            continue
        if any(start in result.stdout for start in RUST_SYMBOL_START):
            return tool, result.stdout
        if readable is None:
            readable = (tool, result.stdout)
    shown = ''
    if readable is not None:
        names = [line.split()[-1] for line in readable[1].splitlines()
                 if line.strip() and not line.strip().endswith(b':')]
        shown = (f'; {readable[0]} printed {len(names)} other symbols, among them '
                 + ' '.join(name.decode(errors='replace') for name in names[:8]))
    raise RuntimeError('no symbol tool found a Rust symbol in the library built for the chain image ('
                       + '; '.join(tried) + ')' + shown)


def crate_lines(listing):
    """The lines of a symbol listing that name either crate, each preceded by
    the object it is listed under."""
    found, member = [], None
    for line in listing.splitlines():
        line = line.strip()
        header = re.fullmatch(rb'(?:\S+: )?(\S+):', line)
        if header:
            member = header.group(1).decode()
        if b'chain' in line or b'quantum' in line:
            found.append(f'{member or "no object"}: {line.decode(errors="replace")}')
    return found


def crate_call(listing):
    """Where the wrapper's function and the decoder's are defined in a symbol
    listing. Raise unless separate objects hold them and the wrapper's object
    refers to the decoder's symbol, which is a call that survived."""
    defined_in, referenced_from, member = {}, {}, None
    for line in listing.splitlines():
        line = line.strip()
        header = re.fullmatch(rb'(?:\S+: )?(\S+):', line)
        if header:
            member = header.group(1).decode()
            continue
        fields = line.split()
        if len(fields) < 2 or len(fields[-2]) != 1 or not fields[-1].startswith(RUST_SYMBOL_START):
            continue
        kind, symbol = fields[-2].decode(), fields[-1]
        if kind in ('U', 'u'):
            referenced_from.setdefault(symbol, set()).add(member)
        elif kind.isupper():
            defined_in.setdefault(symbol, member)
    wrappers = [symbol for symbol in defined_in if WRAPPER_SYMBOL.fullmatch(symbol)]
    decoders = [symbol for symbol in defined_in if DECODER_SYMBOL.fullmatch(symbol)]
    if len(wrappers) != 1 or len(decoders) != 1:
        raise RuntimeError(f'the library defines {len(wrappers)} wrapper and {len(decoders)} decoder functions')
    wrapper, decoder = wrappers[0], decoders[0]
    call = {'wrapper': wrapper.decode(), 'decoder': decoder.decode(),
            'wrapper_object': defined_in[wrapper], 'decoder_object': defined_in[decoder]}
    if call['wrapper_object'] == call['decoder_object']:
        raise RuntimeError('the wrapper and the decoder ended up in one object file')
    if call['wrapper_object'] not in referenced_from.get(decoder, ()):
        raise RuntimeError(f"{call['wrapper_object']} defines the wrapper but does not call the decoder crate")
    return call


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--in', dest='compiler', required=True, help='Source-built compiler that built the image')
    parser.add_argument('--build-dir', type=Path, required=True,
                        help='Image build directory holding standard.bin, minimal.bin and the SCI files')
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    build = args.build_dir.resolve()
    out = args.out.resolve()
    if out.exists() and any(out.iterdir()):
        parser.error('--out must be new or empty')
    needed = ('standard.bin', 'minimal.bin', 'kernel-standard.bin', 'libspace.sci', 'libchain.sci', 'user-chain.sci')
    missing = [name for name in needed if not (build / name).is_file()]
    if missing:
        parser.error('--build-dir lacks ' + ', '.join(missing) + '; build the images first')
    out.mkdir(parents=True, exist_ok=True)
    report = {
        'started_utc': datetime.now(timezone.utc).isoformat(),
        'compiler': str(Path(args.compiler).resolve()),
        'build_dir': str(build),
        'image_sha256': sha(build / 'standard.bin'),
        'scenarios': [],
    }

    def save():
        (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')

    def scenario(name, action):
        entry = {'name': name, 'status': 'running'}
        report['scenarios'].append(entry)
        save()
        try:
            action()
        except (RuntimeError, OSError, subprocess.SubprocessError) as error:
            entry.update(status='failed', error=str(error))
        else:
            entry['status'] = 'passed'
        print(entry['status'].upper() + ': ' + name, flush=True)
        if entry['status'] == 'failed':
            print('  reason: ' + entry['error'], flush=True)
        save()
        return entry['status'] == 'passed'

    def host_rust():
        result = subprocess.run(
            ['cargo', 'run', '--quiet', '--locked', '--manifest-path', str(ORACLE),
             '--target-dir', str(out / 'oracle')],
            text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=900)
        (out / 'oracle.log').write_text(result.stdout)
        if result.returncode != 0:
            raise RuntimeError(f'host Cargo build of the wrapper failed; see {out / "oracle.log"}')
        lines = [line.encode() for line in result.stdout.splitlines() if line.startswith('chain: ')]
        report['host_rust_lines'] = [line.decode() for line in lines]
        if lines != EXPECTED:
            raise RuntimeError(f'host Rust printed {lines}, expected {EXPECTED}')

    def chain_lines(image, name):
        """Boot `image`, run the chain guest and return its lines with the imports the loader bound."""
        boot = Boot(image, out, name)
        try:
            start = boot.command('chain', b'SCI: component returned status 0x0000000000000000')
            lines = boot.lines(start, b'chain: ')
            bound = None
            for line in bytes(boot.log[start:]).split(b'\n'):
                if b'SCI: bound ' in line and b' imports' in line:
                    bound = int(line.split(b'SCI: bound ')[1].split(b' ')[0])
            boot.halt()
        finally:
            (out / (name + '.log')).write_bytes(boot.log)
            boot.close()
        return lines, bound

    def guest_matches_host():
        lines, bound = chain_lines(build / 'standard.bin', 'standard')
        report['rust_guest_lines'] = [line.decode() for line in lines]
        report['imports_bound'] = bound
        _exports, imports = sci_table(build / 'user-chain.sci')
        if bound != imports:
            raise RuntimeError(f'the loader bound {bound} imports of a guest with {imports} import records')
        if lines != EXPECTED:
            raise RuntimeError(f'chain printed {lines}, expected {EXPECTED}')

    def library_is_self_contained():
        exports, imports = sci_table(build / 'libchain.sci')
        report['chain_library'] = {'exports': sorted(exports), 'imports': imports}
        if exports != {'chain_decode_u32'} or imports != 0:
            raise RuntimeError(f'libchain.sci exports {sorted(exports)} and imports {imports} records')

    def built_library_keeps_the_call():
        """The library the compiler builds for the image holds a call from the
        wrapper's function to the decoder crate's function, in separate objects."""
        archives = list((build / 'libchain').rglob('libin_package_deps.a'))
        if len(archives) != 1:
            found = ', '.join(str(path.relative_to(build)) for path in archives) or 'none'
            raise RuntimeError(f'expected one library built for the chain image under libchain, '
                               f'found {len(archives)}: {found}')
        tool, listing = symbols(archives[0])
        (out / 'chain-library.symbols.txt').write_bytes(listing)
        lines = crate_lines(listing)
        report['chain_listing'] = {'tool': tool, 'library': str(archives[0].relative_to(build)),
                                   'lines_naming_a_crate': lines}
        try:
            report['chain_call'] = crate_call(listing)
        except RuntimeError as error:
            raise RuntimeError(f'{error}; the lines naming either crate are '
                               + ' | '.join(lines[:24] or ['none'])) from None
        call = report['chain_call']
        print(f'  {tool}: {call["wrapper"]} in {call["wrapper_object"]} refers to '
              f'{call["decoder"]} in {call["decoder_object"]}', flush=True)

    def repacked(name, kinds):
        image = out / name
        records = [f'{kind}:{build / file}' for kind, file in kinds]
        subprocess.run([sys.executable, str(ROOT / 'scripts/pack-sci-image.py'),
                        str(build / 'kernel-standard.bin'), str(image), *records],
                       check=True, stdout=subprocess.DEVNULL)
        return image

    def runs_without_base64_library():
        # The decoder crate is linked into the chain library, so the Base64 shared library is not needed.
        image = repacked('no-base64-library.bin', [(LIBSPACE_KIND, 'libspace.sci'), (LIBRARY_KIND, 'libchain.sci'),
                                                    (GUEST_KIND, 'user-chain.sci')])
        lines, _bound = chain_lines(image, 'no-base64-library')
        if lines != EXPECTED:
            raise RuntimeError(f'without the Base64 shared library chain printed {lines}')

    def refused_without_chain_library():
        image = repacked('no-chain-library.bin', [(LIBSPACE_KIND, 'libspace.sci'), (GUEST_KIND, 'user-chain.sci')])
        boot = Boot(image, out, 'no-chain-library')
        try:
            start = boot.command('chain', b'SCI: DENIED unresolved import chain_decode_u32')
            if b'SCI: domain ' in boot.log[start:]:
                raise RuntimeError('mapped the chain domain before refusing it; see no-chain-library.log')
            if boot.lines(start, b'chain: '):
                raise RuntimeError('chain printed output without its library; see no-chain-library.log')
            boot.halt()
        finally:
            (out / 'no-chain-library.log').write_bytes(boot.log)
            boot.close()

    def boot_records():
        standard = boot_kinds(build / 'standard.bin')
        minimal = boot_kinds(build / 'minimal.bin')
        report['standard_boot_kinds'] = standard
        report['minimal_boot_kinds'] = minimal
        for kind in (LIBRARY_KIND, GUEST_KIND):
            if kind not in standard:
                raise RuntimeError(f'the standard image lacks boot record {kind}')
            if kind in minimal:
                raise RuntimeError(f'the minimal image lists boot record {kind}')

    def absent_from_minimal_image():
        boot = Boot(build / 'minimal.bin', out, 'minimal')
        try:
            start = boot.send(b'chain\n')
            boot.wait(b'\n', boot.wait(b'unavailable in minimal image', start))
            boot.wait(b'space> ', start)
            answer = bytes(boot.log[start:])
            if b'SCI: ' in answer or b'chain: ' in answer:
                raise RuntimeError('the minimal image loaded or ran the chain guest; see minimal.log')
            boot.halt()
        finally:
            (out / 'minimal.log').write_bytes(boot.log)
            boot.close()

    scenario('host Rust prints the chain lines', host_rust)
    scenario('chain guest matches host Rust and the loader bound every import record', guest_matches_host)
    scenario('the chain library imports nothing', library_is_self_contained)
    scenario('the library built for the image keeps a call from the wrapper to the decoder crate',
             built_library_keeps_the_call)
    scenario('chain guest runs without the Base64 shared library', runs_without_base64_library)
    scenario('refused without the chain library', refused_without_chain_library)
    scenario('boot records of the chain library and guest are in the standard image only', boot_records)
    scenario('absent from the minimal image, which has neither the guest nor its library', absent_from_minimal_image)

    report['finished_utc'] = datetime.now(timezone.utc).isoformat()
    report['status'] = 'passed' if all(entry['status'] == 'passed' for entry in report['scenarios']) else 'failed'
    save()
    print(f"{report['status']}: crate chain guest checked against host Rust; {out}")
    return 0 if report['status'] == 'passed' else 1


if __name__ == '__main__':
    raise SystemExit(main())
