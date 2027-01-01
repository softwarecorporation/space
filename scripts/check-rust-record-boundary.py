#!/usr/bin/env python3
"""Reproduce the SCI record-return refusals separately from guest execution."""
import argparse
from pathlib import Path
import subprocess

CONSTRUCTOR = '''struct Pair<T> { a: T, b: T }
static mut TRACE: i64 = 0;
fn record(n: i64) -> i64 { unsafe { TRACE = TRACE * 10 + n; } n }
fn make() -> Pair<i64> { Pair { b: record(4), a: record(2) } }
'''
CALLER = 'fn generic_trace() -> i64 { make(); unsafe { TRACE } }\n'

# Compile the constructor alone to reach allocation before the caller's error check.
PROBES = {
    '9a7cd3c6': ('generic_trace', CONSTRUCTOR + CALLER,
                 'in: x86_64-lower: `generic_trace` uses throw/try/propagate without a runtime-provided writable error slot'),
    'd3384380': ('make', CONSTRUCTOR,
                 'in: SCI array allocation in `make` requires a target allocator and failure handler declaration; target runtime declarations are not yet supported'),
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--in', dest='compiler', required=True)
    parser.add_argument('--revision', choices=PROBES, required=True)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=False)
    entry, source, expected = PROBES[args.revision]
    path = args.out / 'record.rs'
    path.write_text(source)
    image = args.out / 'record.sci'
    result = subprocess.run([args.compiler, 'compile', '--path', path, '--entry', entry,
                             '--target', 'native', '--target-triple', 'x86_64-unknown-none',
                             '--emit', 'sci', '--base', '0x39000000', '--out', image],
                            capture_output=True, text=True, timeout=120)
    (args.out / 'compiler.log').write_text(result.stdout + result.stderr)
    if result.returncode <= 0 or image.exists() or expected not in result.stderr.splitlines():
        raise SystemExit(f'Unexpected SCI record-return result ({result.returncode}): {result.stdout}{result.stderr}')
    print(f'PASS: {args.revision} refused the SCI record return: {expected}')


if __name__ == '__main__':
    main()
