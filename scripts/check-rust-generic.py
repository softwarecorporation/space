#!/usr/bin/env python3
"""Compare generic scalar calls in field initializers with the same Rust crate built by Cargo."""
import argparse
import difflib
import hashlib
import json
from pathlib import Path
import subprocess

from guest_boot import Boot, boot_kinds

ROOT = Path(__file__).resolve().parents[1]
ORACLE = ROOT / 'components/guests/generic-oracle/Cargo.toml'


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
        if len(expected) != 2:
            raise RuntimeError(f'expected two host traces, got {expected}')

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
        report['status'] = 'passed'
        print(f'PASS: both generic scalar traces match host Rust; {out}')
        return 0
    finally:
        (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    raise SystemExit(main())
