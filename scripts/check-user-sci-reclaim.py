"""Exercise the real SCI loader through the serial shell beyond both 64-slot limits."""
import os
from pathlib import Path
import re
import select
import struct
import subprocess
import sys
import time

build = Path(sys.argv[1])
hello = bytearray((build / "user-hello.sci").read_bytes())
# Keep the manifest valid. The packed image is refused before a domain exists.
count, table = struct.unpack_from("<QQ", hello, 48)
assert count > 0
name, = struct.unpack_from("<Q", hello, table + (count - 1) * 16)
hello[name] = ord("!")
(build / "missing.sci").write_bytes(hello)
# A v1 guest with no grants requests a channel of capacity 1. int 80 returns
# the syscall result to the loader; a successful creation would be nonzero.
code = bytes.fromhex("b8 05000000 bf 01000000 cd80")
header = struct.pack("<4Q", 0x5343490000000001, 0, 0x40000020, 32 + len(code))
(build / "no-graph.sci").write_bytes(header + code)
image = build / "reclaim.bin"
subprocess.run([
    sys.executable, Path(__file__).with_name("pack-sci-image.py"), build / "kernel.bin", image,
    f"1:{build / 'no-graph.sci'}", f"7:{build / 'libspace.sci'}",
    f"5:{build / 'missing.sci'}", f"6:{build / 'user-echo.sci'}",
], check=True, stdout=subprocess.DEVNULL)


def prompt(command=None):
    if command:
        vm.stdin.write(command + b"\n")
        vm.stdin.flush()
    output = bytearray()
    deadline = time.monotonic() + 30
    while not output.endswith(b"space> "):
        remaining = deadline - time.monotonic()
        if remaining <= 0 or not select.select([vm.stdout], [], [], remaining)[0]:
            raise TimeoutError((command, output[-500:]))
        chunk = os.read(vm.stdout.fileno(), 4096)
        if not chunk:
            raise RuntimeError((command, output[-500:]))
        output.extend(chunk)
    return bytes(output)


def resources():
    snapshot = prompt(b"snapshot")
    status = prompt(b"status")
    memory = prompt(b"mem")
    assert b"checkpoint version" in snapshot and b" caps " in status
    assert b"kernel heap unallocated:" in memory
    return snapshot, status, memory


vm = subprocess.Popen([
    "qemu-system-x86_64", "-kernel", str(image), "-m", "256M", "-display", "none",
    "-serial", "stdio", "-no-reboot",
], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
try:
    prompt()
    # Leave exactly one domain and one capability. The cap command revokes
    # each public handle; those tombstones must not be recycled for guests.
    caps = int(re.search(rb"caps (0x[0-9a-f]+)", prompt(b"status"))[1], 16)
    for _ in range(63 - caps):
        assert b"cap OK" in prompt(b"cap")
    for _ in range(63):
        if b"total 0x000000000000003f" in prompt(b"domain"):
            break
    else:
        raise AssertionError("could not reserve the last domain")
    snapshot = prompt(b"snapshot")
    # Warm the provider registry and frame pool once.
    warm = prompt(b"uecho")
    domain = b"0x000000000000003f"
    assert b"SCI: domain " + domain + b"," in warm and b"user echo SCI" in warm, warm
    before = resources()
    assert before[0] == snapshot
    last_id = 0
    for i in range(80):
        denied = prompt(b"hello")
        assert b"DENIED unresolved import !" in denied and b"registered component" not in denied, (i, denied)
        assert b"SCI: domain" not in denied and b"SCI: bound" not in denied, (i, denied)
        restricted = prompt(b"sci")
        assert b"component returned status 0x0000000000000000" in restricted, (i, restricted)
        ran = prompt(b"uecho")
        assert b"user echo SCI" in ran and b"component returned status 0x0000000000004543" in ran, (i, ran)
        for output in (restricted, ran):
            assert b"SCI: domain " + domain + b"," in output, (i, output)
        for output in (restricted, ran):
            identity = int(re.search(rb"registered component object id (0x[0-9a-f]+)", output)[1], 16)
            assert identity > last_id
            last_id = identity
    after = resources()
    assert before == after, (before, after)
    assert b"total 0x0000000000000040" in prompt(b"domain")
    full = resources()
    for _ in range(2):
        assert b"domain_create failed" in prompt(b"uecho")
    assert resources() == full
    assert b"cap OK" in prompt(b"cap")
    assert b"cap_mint failed" in prompt(b"uecho")
    print("PASS: 80 refused binds, 80 denied CPL3 channel requests and 80 linked returns left the last domain and grant unchanged with fresh IDs, unchanged graph and heap; full tables refused cleanly")
finally:
    vm.kill()
    vm.wait()
