#!/usr/bin/env python3
"""Run upstream asm-coreutils twice per VM and check Linux ELF refusals."""

import argparse
from pathlib import Path
import select
import struct
import subprocess
import sys
import time


READY = b"linux: ready\n"
EXIT = b"linux: exit 0\n"
INVALID = b"linux: invalid ELF\n"
PACK = Path(__file__).with_name("pack-sci-image.py")
CASES = {
    "cat": [(b"space\nconsole\n", b"space\nconsole\n"), (b"again", b"again")],
    "wc": [(b"one two\nthree", b"      1       3      13\n"),
           (b"a\tb\nc d\n", b"      2       4       8\n")],
    "hexdump": [
        (b"Space\n", b"00000000  53 70 61 63 65 0a".ljust(60) + b"|Space.|\n00000006\n"),
        (b"1234567890", b"00000000  31 32 33 34 35 36 37 38  39 30".ljust(60)
         + b"|1234567890|\n0000000a\n"),
    ],
    "rev": [(b"Space\nabc\n", b"ecapS\ncba\n"), (b"last line", b"enil tsal")],
}


def malformed(elf):
    phoff, = struct.unpack_from("<Q", elf, 32)
    size, count = struct.unpack_from("<HH", elf, 54)
    loads = {}
    for pos in range(phoff, phoff + size * count, size):
        kind, flags, offset, address, _, filesz = struct.unpack_from("<IIQQQQ", elf, pos)
        if kind == 1:  # PT_LOAD
            loads.setdefault(flags, (pos, offset, address, filesz))
    header, _, base, _ = loads[4]  # R
    text, offset, address, length = loads[5]  # RX
    yield "truncated", elf[:offset + length - 1]
    for name, pos, fmt, value in [
        ("wx", text + 4, "<I", 7),
        ("entry", 24, "<Q", base),
        ("overlap", header + 40, "<Q", address - base + 1),  # p_memsz
    ]:
        bad = bytearray(elf)
        struct.pack_into(fmt, bad, pos, value)
        yield name, bad


def receive(stream, *markers):
    data = bytearray()
    deadline = time.monotonic() + 20
    while select.select([stream], [], [], max(0, deadline - time.monotonic()))[0]:
        byte = stream.read(1)  # Leave a coalesced next-ready marker for the next read.
        if not byte or time.monotonic() > deadline:
            break
        data.extend(byte)
        if data.endswith(markers):
            return bytes(data)
    raise AssertionError(f"Expected {markers!r}, serial tail: {data[-512:]!r}")


def check(args, name, executable, cases):
    print(f"Checking {name}", flush=True)
    image = args.build_dir / f"linux-{name}.bin"
    subprocess.run([sys.executable, PACK, args.kernel, image, f"46:{executable}"], check=True)
    packed = image.read_bytes()
    table, = struct.unpack_from("<Q", packed, 0xF00)
    kind, address, size, flags = struct.unpack_from("<4Q", packed, table - 0x100000 + 16)
    start = address - 0x100000
    if (kind, flags) != (46, 0) or packed[start:start + size] != executable.read_bytes():
        raise AssertionError(f"{name}: executable or boot authority changed")
    with subprocess.Popen(
        ["qemu-system-x86_64", "-accel", "tcg", "-kernel", image, "-m", "512M",
         "-display", "none", "-monitor", "none", "-serial", "stdio", "-no-reboot"],
        stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0,
    ) as vm:
        try:
            boot = receive(vm.stdout, READY, INVALID)
            expected = READY if cases else INVALID
            if boot.splitlines(keepends=True)[-1] != expected:
                raise AssertionError(f"Expected {expected!r}, got {boot[-512:]!r}")
            for payload, output in cases:
                vm.stdin.write(payload + b"\x04")
                actual = receive(vm.stdout, EXIT, READY, INVALID)
                if actual != output + EXIT:
                    raise AssertionError(f"For {payload!r} expected {output + EXIT!r}, got {actual!r}")
                restart = receive(vm.stdout, READY, INVALID)
                if restart != READY:
                    raise AssertionError(f"Unexpected relaunch: {restart!r}")
        finally:
            vm.terminate()
            try:
                vm.wait(timeout=3)
            except subprocess.TimeoutExpired:
                vm.kill()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--kernel", type=Path, required=True)
    parser.add_argument("--bin-dir", type=Path, required=True)
    parser.add_argument("--build-dir", type=Path, required=True)
    args = parser.parse_args()
    args.build_dir.mkdir(parents=True, exist_ok=True)
    for sources, error in [([args.kernel], b"expected an x86_64 ELF"),
                           ([args.bin_dir / "cat", args.bin_dir / "wc"], b"duplicate Linux executable")]:
        result = subprocess.run([sys.executable, PACK, args.kernel, args.build_dir / "bad.bin",
                                 *(f"46:{path}" for path in sources)], capture_output=True)
        if not result.returncode or error not in result.stderr:
            raise AssertionError(f"Expected {error!r}, got {result.stderr!r}")
    for name, cases in CASES.items():
        check(args, name, args.bin_dir / name, cases)
    for name, data in malformed((args.bin_dir / "cat").read_bytes()):
        path = args.build_dir / f"cat-{name}.elf"
        path.write_bytes(data)
        check(args, name, path, [])
    print("PASS: Linux console stdin, stdout, relaunch and ELF refusals")


if __name__ == "__main__":
    main()
