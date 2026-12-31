"""Exercise the real SCI loader through the serial shell beyond both 64-slot limits."""
import os
from pathlib import Path
import re
import select
import struct
import subprocess
import sys
import time

from sci_fixture import check_binding, fixture_events


def require(condition, evidence):
    if not condition:
        raise AssertionError(evidence)


build = Path(sys.argv[1])
hello_events = fixture_events(build / 'user-hello.sci', 0x70000040, 'lib-write lib-nl', user=True)
echo_events = fixture_events(build / 'user-echo.sci', 0x71000040, 'lib-write lib-write-hex lib-write', user=True)
hello = bytearray((build / "user-hello.sci").read_bytes())
# Keep the manifest valid. The packed image is refused before a domain exists.
count, table = struct.unpack_from("<QQ", hello, 48)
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
        transcript.write(chunk)
        output.extend(chunk)
    return bytes(output)


def resources():
    snapshot = prompt(b"snapshot")
    status = prompt(b"status")
    memory = prompt(b"mem")
    require(b"checkpoint version" in snapshot and b" caps " in status, (snapshot, status))
    require(b"kernel heap unallocated:" in memory, memory)
    return snapshot, status, memory


def echo():
    reply = prompt(b"uecho")
    check_binding(reply, echo_events)
    lines = [line.strip() for line in reply.splitlines() if line.strip()]
    require(lines[-5:-3] == [b"user echo SCI", b"0000000000004543"], reply)
    require(lines[-3].startswith(b"space: sys_exit(code=0x0000000000004543) from thread "), reply)
    require(lines[-2] == b"SCI: component returned status 0x0000000000004543", reply)
    return reply


def refused(command, manifest, reason):
    reply = prompt(command)
    lines = [line.strip() for line in reply.decode().splitlines() if line.strip()]
    require(lines == [command.decode(), manifest, 'SCI: ' + reason, 'space>'], reply)


transcript = (build / 'reclaim.log').open('wb')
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
        require(b"cap OK" in prompt(b"cap"), 'cap reservation failed')
    for _ in range(63):
        if b"total 0x000000000000003f" in prompt(b"domain"):
            break
    else:
        raise AssertionError("could not reserve the last domain")
    snapshot = prompt(b"snapshot")
    # Warm the provider registry and frame pool once.
    warm = echo()
    domain = b"0x000000000000003f"
    require(b"SCI: domain " + domain + b"," in warm, warm)
    before = resources()
    require(before[0] == snapshot, (before[0], snapshot))
    last_id = 0
    for i in range(80):
        refused(b'hello', hello_events[0], 'DENIED unresolved import !ib-nl')
        restricted = prompt(b"sci")
        check_binding(restricted, ['SCI: manifest ok, caps 0x0000000000000000 entry 0x0000000040000020'])
        require(restricted.splitlines()[-2].strip() == b"SCI: component returned status 0x0000000000000000", (i, restricted))
        for output in (restricted, echo()):
            require(b"SCI: domain " + domain + b"," in output, (i, output))
            identity = int(re.search(rb"registered component object id (0x[0-9a-f]+)", output)[1], 16)
            require(identity > last_id, (i, output))
            last_id = identity
    after = resources()
    require(before == after, (before, after))
    require(b"total 0x0000000000000040" in prompt(b"domain"), 'domain table not full')
    full = resources()
    for _ in range(2):
        refused(b'uecho', echo_events[0], 'domain_create failed')
    require(resources() == full, 'resources changed on domain refusal')
    require(b"cap OK" in prompt(b"cap"), 'last cap reservation failed')
    refused(b'uecho', echo_events[0], 'cap_mint failed')
    print("PASS: 80 refused binds, 80 denied CPL3 channel requests and 80 linked returns left the last domain and grant unchanged with fresh IDs, unchanged graph and heap; full tables refused cleanly")
finally:
    transcript.close()
    vm.kill()
    vm.wait()
