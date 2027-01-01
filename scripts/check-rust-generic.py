#!/usr/bin/env python3
"""Compare generic scalar calls in field initializers with the same Rust crate built by Cargo."""
import argparse
import difflib
import hashlib
import json
from pathlib import Path
import subprocess
import sys

from guest_boot import Boot, boot_kinds

ROOT = Path(__file__).resolve().parents[1]
ORACLE = ROOT / 'components/guests/generic-oracle/Cargo.toml'
EXPECTED = ['generic: u8 then i64 -> 2437', 'generic: i64 then u8 -> 4237']


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--in', dest='compiler', type=Path, required=True)
    parser.add_argument('--build-dir', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    out = args.out.resolve()
    if out.exists() and any(out.iterdir()):
        parser.error('--out must be new or empty')
    out.mkdir(parents=True, exist_ok=True)
    image = args.build_dir / 'standard.bin'
    report = {'compiler': str(args.compiler.resolve()),
              'compiler_sha256': hashlib.sha256(args.compiler.read_bytes()).hexdigest(),
              'image_sha256': hashlib.sha256(image.read_bytes()).hexdigest(), 'status': 'failed'}
    try:
        for variant in ('standard', 'minimal'):
            kinds = boot_kinds(args.build_dir / (variant + '.bin'))
            for kind in (83, 84):
                if kinds.count(kind) != (1 if variant == 'standard' else 0):
                    raise RuntimeError(f'{variant}: unexpected boot records for kind {kind}')

        with (out / 'oracle.log').open('wb') as log:
            subprocess.run(['cargo', 'run', '--quiet', '--locked', '--manifest-path', ORACLE,
                            '--target-dir', out / 'oracle'], stdout=log, check=True, timeout=900)
        expected = (out / 'oracle.log').read_text().splitlines()
        report['host_rust_lines'] = expected
        if expected != EXPECTED:
            raise RuntimeError(f'host Rust printed {expected}, expected {EXPECTED}')

        boot = Boot(image, out, 'standard')
        try:
            start = boot.command('generic', b'SCI: component returned status 0x0000000000000000')
            # Compare all guest output, excluding the kernel's sys_exit diagnostic.
            registered = boot.wait(b'SCI: registered component object id ', start)
            first = boot.wait(b'\n', registered) + 1
            end = boot.wait(b'space: sys_exit(code=0x0000000000000000)', first)
            actual = boot.log[first:end].decode().splitlines()
            report['rust_guest_lines'] = actual
            boot.halt()
        finally:
            (out / 'standard.log').write_bytes(boot.log)
            boot.close()
        if actual != expected:
            print('\n'.join(difflib.unified_diff(expected, actual, 'oracle.log', 'standard.log', lineterm='')))
            return 1
        missing = out / 'no-generic-library.bin'
        subprocess.run([sys.executable, ROOT / 'scripts/pack-sci-image.py',
                        args.build_dir / 'kernel-standard.bin', missing,
                        f'7:{args.build_dir}/libspace.sci', f'84:{args.build_dir}/user-generic.sci'],
                       check=True, stdout=subprocess.DEVNULL)
        for name, path, marker in (
            ('no-generic-library', missing, b'SCI: DENIED unresolved import generic_trace'),
            ('minimal', args.build_dir / 'minimal.bin', b'unavailable in minimal image'),
        ):
            boot = Boot(path, out, name)
            try:
                start = boot.command('generic', marker)
                boot.wait(b'space> ', start)
                forbidden = b'SCI: ' if name == 'minimal' else b'SCI: domain '
                if forbidden in boot.log[start:] or b'generic: ' in boot.log[start:]:
                    raise RuntimeError(f'{name}: mapped or ran the guest; see {name}.log')
                boot.halt()
            finally:
                (out / (name + '.log')).write_bytes(boot.log)
                boot.close()
        report['status'] = 'passed'
        print(f'PASS: generic traces match host Rust; missing-library and minimal checks passed; {out}')
        return 0
    finally:
        (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    raise SystemExit(main())
