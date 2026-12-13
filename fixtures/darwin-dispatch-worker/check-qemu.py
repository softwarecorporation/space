"""Check an already packed worker image; the host owns the VM deadline."""

import asyncio
from pathlib import Path
import sys


async def check(image):
    vm = await asyncio.create_subprocess_exec(
        "qemu-system-x86_64", "-cpu", "Nehalem,+rdrand", "-kernel", image, "-m", "512M",
        "-display", "none", "-monitor", "none", "-serial", "stdio", "-no-reboot",
        stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE)

    normal = Path(__file__).with_name("expected.txt").read_bytes() + b"darwin: process exit 0\n"
    fault = b"dispatch worker: faulting\ndarwin: process exit -1\n"
    priority = b"dispatch priority: H1 H2 D1 D2\ndarwin: process exit 0\n"
    cases = [(b"space fault", fault), (b"space", normal), (b"space", normal),
             (b"space priority", priority)]

    try:
        await asyncio.wait_for(vm.stdout.readuntil(b"space> "), timeout=40)
        for mode, expected in cases:
            command = b"darwinrun worker " + mode + b"\n"
            vm.stdin.write(command)
            transcript = await asyncio.wait_for(vm.stdout.readuntil(b"space> "), timeout=40)
            if transcript != command + expected + b"space> ":
                sys.exit(f"dispatch worker: unexpected serial transcript {transcript!r}")
    except asyncio.TimeoutError:
        sys.exit("dispatch worker: no prompt/return before the host deadline")
    finally:
        if vm.returncode is None:
            vm.kill()
        await vm.wait()
    print("dispatch worker: contained fault, two clean launches, high before default, FIFO within each")


if len(sys.argv) != 2:
    sys.exit("usage: python3 check-qemu.py packed-kernel.bin")
asyncio.run(check(sys.argv[1]))
