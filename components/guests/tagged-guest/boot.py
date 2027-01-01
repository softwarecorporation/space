#!/usr/bin/env python3
"""Compare the direct Rust caller with host Cargo. From the Space root:

    export IN=/absolute/path/to/in INAUGURATION_DIR=/path/to/compiler/checkout
    rustup target add x86_64-unknown-none
    export BUILD_DIR=$(mktemp -d)
    bash scripts/build-images.sh --variant standard
    python3 components/guests/tagged-guest/boot.py

Use a fresh BUILD_DIR per run. On macOS, if QEMU needs OpenSSL or xz from
Wax, install them under ~/.local/wax/opt. The boot step searches there too.
"""
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import sys

guest = Path(__file__).resolve().parent
scripts = guest.parents[2] / 'scripts'
sys.path.insert(0, str(scripts))
crosslib = runpy.run_path(str(scripts / 'check-rust-crosslib.py'))
build = Path(os.environ['BUILD_DIR']).resolve()
out = build / 'direct'
out.mkdir()
shutil.copytree(guest, out / 'tagged-guest', ignore=shutil.ignore_patterns('target', '.build'))
shutil.copytree(guest.parent / 'libtagged', out / 'libtagged')
for source, entry, base, name in [
    (out / 'tagged-guest/guest.inx', 'tagged_guest_entry', '0x5E000000', 'guest'),
    (out / 'libtagged/lib.inx', 'tagged_decode', '0x3A000000', 'wrapper'),
    (guest.parent / 'tagged-report.in', 'tagged-report', '0x3B000000', 'report'),
]:
    subprocess.run([os.environ['IN'], 'compile', '--path', source, '--entry', entry,
                    '--target', 'native', '--target-triple', 'x86_64-unknown-none',
                    '--emit', 'sci', '--base', base, '--out', out / (name + '.sci')], check=True)

_, _, imports = crosslib['symbols'](out / 'guest.sci')
print('Guest imports:', imports, flush=True)
assert set(imports) == {'tagged-report'}, imports
image = out / 'direct.bin'
subprocess.run([sys.executable, scripts / 'pack-sci-image.py', build / 'kernel-standard.bin', image,
                f'7:{build}/libspace.sci', f'76:{build}/libbase64.sci', f'79:{out}/wrapper.sci',
                f'81:{out}/report.sci', f'82:{out}/guest.sci'], check=True)

(out / 'Cargo.toml').write_text(f'''[package]
name = "direct-host"
version = "0.1.0"
edition = "2021"
[dependencies]
tagguest = {{ path = "tagged-guest" }}
tagged = {{ path = "libtagged" }}
quantum = {{ path = "{guest.parent / 'libbase64'}" }}
''')
(out / 'src').mkdir()
(out / 'src/main.rs').write_text('''#[export_name = "tagged-report"]
pub unsafe extern "C" fn report(ptr: *const u8, len: i64) -> i64 {
    let data = std::slice::from_raw_parts(ptr, len as usize);
    let text = std::str::from_utf8(data).unwrap();
    let value = data.get(tagged::offset(data) as usize..).map(quantum::decode).unwrap_or(u32::MAX);
    if value == u32::MAX {
        println!("tagged: {text} -> invalid");
    } else {
        println!("tagged: {text} -> {value}");
    }
    0
}
fn main() { assert_eq!(tagguest::run(&[]), 0); }
''')
expected = subprocess.check_output(['cargo', 'run', '--offline', '--quiet'], cwd=out).splitlines()
inputs = crosslib['INPUTS']
assert len(expected) == len(inputs), expected
for line, text in zip(expected, inputs):
    assert line.startswith(f'tagged: {text} -> '.encode()), line

if sys.platform == 'darwin':
    wax = Path.home() / '.local/wax/opt'
    fallback = os.environ.get('DYLD_FALLBACK_LIBRARY_PATH', '/usr/local/lib:/usr/lib')
    os.environ['DYLD_FALLBACK_LIBRARY_PATH'] = f'{wax}/xz/lib:{wax}/openssl@3/lib:{fallback}'

boot = crosslib['Boot'](image, out, 'direct')
try:
    start = boot.command('chain', b'SCI: component returned status 0x0000000000000000')
    actual = boot.lines(start, b'tagged: ')
    assert actual == expected, (actual, expected)
    print('PASS: Rust guest returned 0 and matched host Cargo', *[s.decode() for s in actual], sep='\n')
    boot.halt()
finally:
    (out / 'direct.log').write_bytes(boot.log)
    boot.close()
