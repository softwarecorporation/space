#!/usr/bin/env python3
"""Two fixed SCI endpoints: actual PS/2 keyboard -> client pixels, synchronously."""

from boot_fixture_layout import stage_fixture
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import socket
import struct
import subprocess
import sys
import time

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--in", dest="compiler", required=True)
parser.add_argument("--build-dir", type=Path, default=Path("/tmp/space-spdp-input"))
args = parser.parse_args()
root = Path(__file__).resolve().parent.parent
out = args.build_dir.resolve()
out.mkdir(parents=True, exist_ok=True)
compiler = Path(args.compiler).resolve()
compiler_hash = hashlib.sha256(compiler.read_bytes()).hexdigest()
(out / "compiler.json").write_text(
    json.dumps(
        {
            "path": str(compiler),
            "sha256": compiler_hash,
            "version": subprocess.check_output(
                [str(compiler), "--version"], text=True
            ).strip(),
        },
        indent=2,
    )
    + "\n"
)
sources = [
    p
    for folder in ("components", "kernel", "protocol", "fixtures/spdp-input")
    for p in (root / folder).rglob("*.in")
]
snapshot = {
    str(p.relative_to(root)): hashlib.sha256(p.read_bytes()).hexdigest()
    for p in sources
}
with (out / "kernel.bin.log").open("w") as log:
    kernel = Path(subprocess.check_output(
        ["bash", root / "scripts/select-kernel.sh", out],
        env={**os.environ, "IN": str(compiler)}, stderr=log, text=True, timeout=180,
    ).strip())
assert kernel.is_file(), (out / "kernel.bin.log").read_text()
for source, entry, extra, output in [
    (
        "components/devices/input.in",
        "input-poll-entry",
        ["--emit", "sci", "--base", "0x50000000"],
        "input.sci",
    ),
    (
        "fixtures/spdp-input/client.in",
        "client-entry",
        ["--emit", "sci", "--base", "0x48000000"],
        "client.sci",
    ),
]:
    with (out / (output + ".log")).open("w") as log:
        subprocess.run(
            [
                str(compiler),
                "compile",
                "--path",
                str(root / source),
                "--entry",
                entry,
                "--target",
                "native",
                "--target-triple",
                "x86_64-unknown-none",
                *extra,
                "--out",
                str(out / output),
            ],
            stdout=log,
            stderr=subprocess.STDOUT,
            check=True,
            timeout=180,
        )
    assert (out / output).is_file(), (out / (output + ".log")).read_text()
metadata = json.loads((out / "input.component-metadata.json").read_text())
assert (
    metadata["component"] == "space.input/Input"
    and metadata["entry"] == "input-poll-entry"
    and metadata["target"] == "x86_64-unknown-none"
)
assert [
    (c["name"], c["capability_type"], c["args"])
    for c in metadata["capabilities_required"]
] == [("serial", "DebugConsole", ["write"]), ("input", "InputDevice", ["publish"])]
input_image = (out / "input.sci").read_bytes()
assert struct.unpack_from("<Q", input_image, 8)[0] == 3
spec = importlib.util.spec_from_file_location(
    "space_spdp_pack", root / "scripts/pack-spdp-sci.py"
)
module = importlib.util.module_from_spec(spec)
sys.dont_write_bytecode = True
spec.loader.exec_module(module)
client_image = module.translate(
    (out / "client.sci").read_bytes(),
    json.loads((out / "client.component-metadata.json").read_text()),
)
image = kernel.read_bytes()
# The standard kernel extends into the first page of the old input slot.
# The single-service recovery command reads its independent fixture slot.
for physical, limit, blob in [
    (0x2d1000, 0x2e0000, input_image),
    (0x2e0000, 0x2f0000, client_image),
    (0x2f0000, 0x300000, input_image),
]:
    assert physical + len(blob) <= limit and physical + len(blob) < 0x300000, (
        hex(physical), len(blob), hex(limit)
    )
    image = stage_fixture(image, blob, physical)
(out / "combined.bin").write_bytes(image)
serial_path, monitor_path = out / "serial.sock", out / "monitor.sock"
for path in (serial_path, monitor_path):
    if path.exists():
        path.unlink()


def connect(path):
    deadline = time.monotonic() + 20
    while time.monotonic() < deadline:
        channel = socket.socket(socket.AF_UNIX)
        try:
            channel.connect(str(path))
            channel.settimeout(0.2)
            return channel
        except OSError:
            channel.close()
            time.sleep(0.05)
    raise AssertionError(f"no QEMU socket: {path}")


with (out / "qemu.log").open("w") as log:
    qemu = subprocess.Popen(
        [
            "qemu-system-x86_64",
            "-kernel",
            str(out / "combined.bin"),
            "-m",
            "256M",
            "-no-reboot",
            "-vga",
            "std",
            "-display",
            "none",
            "-serial",
            f"unix:{serial_path},server=on,wait=on",
            "-monitor",
            f"unix:{monitor_path},server=on,wait=off",
        ],
        stdout=log,
        stderr=subprocess.STDOUT,
    )
    serial = monitor = None
    data = bytearray()
    try:
        serial, monitor = connect(serial_path), connect(monitor_path)

        def wait(marker, start=0):
            deadline = time.monotonic() + 30
            while marker.encode() not in data[start:] and time.monotonic() < deadline:
                try:
                    chunk = serial.recv(65536)
                    if not chunk:
                        raise AssertionError("serial closed")
                    data.extend(chunk)
                except socket.timeout:
                    pass
            (out / "serial.log").write_bytes(data)
            assert marker.encode() in data[start:], data[-3000:]

        def command(text):
            start = len(data)
            serial.sendall(text + b"\n")
            wait("space> ", start)
            return bytes(data[start:])

        wait("space> ")
        # Keep only the two slots needed by the suspended input/client pair.
        caps = int(re.search(rb"caps (0x[0-9a-f]+)", command(b"status"))[1], 16)
        for _ in range(62 - caps):
            assert b"cap OK" in command(b"cap")
        for _ in range(62):
            if b"total 0x000000000000003e" in command(b"domain"):
                break
        else:
            raise AssertionError("expected two free domains")
        # Exercise a pre-split root mapping. A shallow clone must not free
        # the root's borrowed PT when its own tables are recycled.
        mapped = command(b"map")
        assert b"readback 0x00000000cafebabe" in mapped, mapped
        initial_graph = command(b"snapshot")
        initial_status = command(b"status")
        version = int(re.search(rb"checkpoint version (0x[0-9a-f]+)", initial_graph)[1], 16)
        objects = int(re.search(rb"objects (0x[0-9a-f]+)", initial_status)[1], 16)
        assert b"caps 0x000000000000003e" in initial_status, initial_status

        def check_resources(attempts):
            # The first pair establishes the private record/grant pools. Every
            # attempt gets a new object ID, even if domain creation is refused.
            # The released arena bytes and checkpoint version must then be stable.
            expected = f"objects 0x{objects + attempts:016x}".encode()
            status = re.sub(rb"objects 0x[0-9a-f]+", expected, initial_status)
            status = status.replace(b"caps 0x000000000000003e", b"caps 0x0000000000000040")
            graph = re.sub(rb"objects 0x[0-9a-f]+", expected, initial_graph)
            graph = re.sub(rb"checkpoint version 0x[0-9a-f]+", f"checkpoint version 0x{version + 1:016x}".encode(), graph)
            assert command(b"status") == status, data[-600:]
            assert command(b"snapshot") == graph, data[-600:]

        serial.sendall(b"input app\n")
        wait("seat: two SCI endpoints ready")

        def pixels(phase, name=None):
            path = out / f"{name or phase}.ppm"
            path.unlink(missing_ok=True)
            monitor.sendall(f"screendump {path}\n".encode())
            deadline = time.monotonic() + 5
            while (
                not path.exists() or path.stat().st_size < 1920 * 1080 * 3 + 17
            ) and time.monotonic() < deadline:
                time.sleep(0.05)
            header = path.read_bytes().split(b"\n", 3)
            assert header[:3] == [b"P6", b"1920 1080", b"255"]
            data = header[3]
            for y in range(80, 96):
                for x in range(40, 104):
                    color = bytes((128, 128, 128))
                    if phase == "closed":
                        color = bytes((0, 0, 128))
                    if phase == "a":
                        color = bytes((255, 0, 0)) if x < 60 else bytes((0, 255, 0))
                    if phase == "b":
                        color = bytes((0, 0, 255)) if x < 60 else bytes((255, 255, 0))
                    assert data[(y * 1920 + x) * 3 : (y * 1920 + x) * 3 + 3] == color, (
                        phase,
                        x,
                        y,
                    )
            for x, y in [(39, 80), (104, 80), (40, 79), (40, 96)]:
                assert data[(y * 1920 + x) * 3 : (y * 1920 + x) * 3 + 3] == bytes(
                    (0, 0, 128)
                ), (phase, "bounds", x, y)

        pixels("initial")
        for key, code in [("a", 97), ("b", 98)]:
            start = len(data)
            monitor.sendall(f"sendkey {key}\n".encode())
            wait(f"seat: client pixels updated for key {code}\n", start)
            # Key release/empty polls must not deliver again; app sequence rejects replay.
            time.sleep(0.3)
            pixels(key)
        start = len(data)
        monitor.sendall(b"sendkey esc\n")
        wait("seat: Escape close blue, app retired, no replay PASS", start)
        wait("seat: two renders and one close, stable endpoints/counters PASS", start)
        time.sleep(0.3)
        pixels("closed")
        assert data.count(b"seat: Escape close blue, app retired, no replay PASS") == 1
        assert data.count(b"seat: client pixels updated for key 97\n") == 1
        assert data.count(b"seat: client pixels updated for key 98\n") == 1
        assert (
            data.count(b"SCI: loading seat-input") == 1
            and data.count(b"SCI: loading seat-client") == 1
        )
        assert data.count(b"SCI: domain created") == 2
        wait("space> ", start)
        attempts = 2
        check_resources(attempts)
        memory = command(b"mem")
        assert b"kernel heap unallocated:" in memory
        # Exit with queued damage, an unconsumed seat key or no pending frame.
        for cycle, abort in enumerate(("a", "b", "esc", "a")):
            start = len(data)
            serial.sendall(b"input app\n")
            wait("seat: two SCI endpoints ready", start)
            if abort == "a":
                monitor.sendall(b"sendkey a 20\n")
                wait("seat: client pixels updated for key 97\n", start)
                pixels("a", f"live-{cycle}")
            monitor.sendall(f"sendkey {abort} 20\n".encode())
            wait("seat: SCI proof failed", start)
            wait("space> ", start)
            pixels("closed", f"aborted-{cycle}")
            assert data[start:].count(b"seat: discarding pending client exchange") == int(abort != "esc")
            assert data[start:].count(b"seat: client pixels updated") == int(abort == "a")
            attempts += 2
            check_resources(attempts)
            assert command(b"mem") == memory
            start = len(data)
            serial.sendall(b"input app\n")
            wait("seat: two SCI endpoints ready", start)
            pixels("initial", f"reopened-{cycle}")
            for key, code in [("a", 97), ("b", 98)]:
                mark = len(data)
                monitor.sendall(f"sendkey {key} 20\n".encode())
                wait(f"seat: client pixels updated for key {code}\n", mark)
            monitor.sendall(b"sendkey esc 20\n")
            wait("seat: Escape close blue, app retired, no replay PASS", start)
            wait("space> ", start)
            assert data[start:].count(b"SCI: domain created") == 2
            attempts += 2
            check_resources(attempts)
            assert command(b"mem") == memory, (cycle, data[-600:])
        # A refused second endpoint must unwind the already suspended first.
        assert b"created domain 0x000000000000003e (total 0x0000000000000040)" in command(b"domain")
        memory = command(b"mem")
        for _ in range(2):
            refused = command(b"input app")
            assert b"domain_create failed" in refused and b"seat: SCI proof failed" in refused, refused
            assert refused.count(b"SCI: domain created") == 1
            attempts += 2
            check_resources(attempts)
            assert command(b"mem") == memory
        # Reuse that last domain for a real single-service session.
        start = len(data)
        serial.sendall(b"input sci\n")
        wait("input: retained SCI ready", start)
        monitor.sendall(b"sendkey esc 20\n")
        wait("input: exactly-once, same domain/page, allocation counters unchanged PASS", start)
        wait("space> ", start)
        check_resources(attempts + 1)
        assert command(b"mem") == memory
        saved = command(b"peek 40000000")
        assert b"[0x0000000040000000] = 0x00000000cafebabe" in saved, saved
        print("PASS: five sessions, four aborts, two partial launches and single-service recovery restored pixels, graph, grants and heap")
    finally:
        (out / "serial.log").write_bytes(data)
        if serial:
            serial.close()
        if monitor:
            monitor.close()
        qemu.terminate()
        try:
            qemu.wait(timeout=3)
        except subprocess.TimeoutExpired:
            qemu.kill()
            qemu.wait()
assert snapshot == {
    str(p.relative_to(root)): hashlib.sha256(p.read_bytes()).hexdigest()
    for p in sources
}
assert compiler_hash == hashlib.sha256(compiler.read_bytes()).hexdigest()
(out / "source-hashes.json").write_text(json.dumps(snapshot, indent=2) + "\n")
print(
    "PASS actual PS/2 a/b -> two distinct SCI-client pixel patterns exactly once, Escape teardown blue/retired/no replay; stable endpoints/counters"
)
