#!/usr/bin/env python3
"""End-to-end QEMU visual & interaction gate for Space's SCI v2 desktop shell
(Orbit, Alpenglowed mode, live switching, and expanded apps).
"""
import argparse
import os
import re
import socket
import struct
import subprocess
import sys
import time
import zlib
from pathlib import Path


def load_ppm(path: Path):
    data = path.read_bytes()
    idx = 0
    tokens = []
    while len(tokens) < 4:
        while idx < len(data) and data[idx] in b" \t\r\n":
            idx += 1
        if data[idx:idx + 1] == b"#":
            idx = data.index(b"\n", idx) + 1
            continue
        start = idx
        while idx < len(data) and data[idx] not in b" \t\r\n":
            idx += 1
        tokens.append(data[start:idx])
    if tokens[0] != b"P6":
        raise AssertionError(f"expected P6 PPM, got {tokens[0]!r}")
    w, h, maxv = int(tokens[1]), int(tokens[2]), int(tokens[3])
    if maxv != 255:
        raise AssertionError('expected an 8-bit PPM channel')
    rgb = data[idx + 1:idx + 1 + w * h * 3]
    return w, h, rgb


def save_png(path: Path, w: int, h: int, rgb: bytes):
    raw = bytearray()
    stride = w * 3
    for y in range(h):
        raw.append(0)
        raw.extend(rgb[y * stride:(y + 1) * stride])

    def chunk(tag: bytes, payload: bytes) -> bytes:
        crc = zlib.crc32(tag + payload) & 0xFFFFFFFF
        return struct.pack(">I", len(payload)) + tag + payload + struct.pack(">I", crc)

    ihdr = struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)
    png = (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", ihdr)
        + chunk(b"IDAT", zlib.compress(bytes(raw), level=6))
        + chunk(b"IEND", b"")
    )
    path.write_bytes(png)


class Frame:
    def __init__(self, w: int, h: int, rgb: bytes):
        self.size = (w, h)
        self.w = w
        self.h = h
        self.rgb = rgb

    def getpixel(self, pt):
        x, y = pt
        o = (y * self.w + x) * 3
        return (self.rgb[o], self.rgb[o + 1], self.rgb[o + 2])

    def region(self, x, y, width, height):
        return b"".join(self.rgb[(row * self.w + x) * 3:(row * self.w + x + width) * 3]
                        for row in range(y, y + height))


def check_terminal_header(frame, x, y, width, height):
    background = frame.getpixel((x + 50, y + height + 3))
    if not all(frame.getpixel((x + 50, row)) == background for row in range(y + 2, y + height + 1)):
        raise AssertionError("header seam")
    ink = [col for col in range(x + 100, x + width - 100)
           if any(frame.getpixel((col, row))[0] > 100 for row in range(y + 2, y + height))]
    if ink:
        raise AssertionError("redundant title in the drag region")


def check_top_bar(frame):
    if not frame.getpixel((500, 1)) == frame.getpixel((500, 10)) == (8, 8, 10):
        raise AssertionError("expected flat dark bar")
    if frame.getpixel((1500, 10))[0] <= frame.getpixel((500, 10))[0]:
        raise AssertionError("opaque top bar")
    # Measure the visible clock, independent of date length and side controls.
    center = frame.w // 2
    ink = [(x, y) for x in range(center - 150, center + 150) for y in range(32)
           if frame.getpixel((x, y))[0] > 100]
    if not ink:
        raise AssertionError("missing clock")
    xs, ys = zip(*ink)
    if abs((min(xs) + max(xs) + 1) / 2 - center) > 2:
        raise AssertionError("clock off center")
    if abs((min(ys) + max(ys) + 1) / 2 - 16) > 2:
        raise AssertionError("clock off baseline")


def parse_args():
    p = argparse.ArgumentParser()
    p.add_argument("--image", required=True, help="Path to packed standard.bin")
    p.add_argument("--out-dir", required=True, help="Directory for PNG screenshots")
    p.add_argument("--qemu", default="qemu-system-x86_64")
    p.add_argument("--window-probe", action="store_true", help="Run the instrumented SCI window isolation image")
    return p.parse_args()


GUEST_FAILURE = re.compile(
    r"window: CPL3 activation (?:aborted|timed out)|desktop-sci: (?:presentation failed|framebuffer unavailable)"
)


def wait_for(sock, buf, needle, timeout=30.0, *, log=None):
    deadline = time.monotonic() + timeout
    while True:
        match = buf[0].find(needle)
        failure = GUEST_FAILURE.search(buf[0])
        # A probe may explicitly expect one fault. Never skip an earlier failure
        # to reach that fault, a focus change or a compositor-only ready frame.
        if failure and (match < 0 or failure.start() < match):
            raise RuntimeError(f"{failure.group()} while waiting for {needle!r}; tail:\n{buf[0][-800:]}")
        if match >= 0:
            return
        rem = deadline - time.monotonic()
        if rem <= 0:
            raise RuntimeError(
                f"timed out waiting for {needle!r}; tail:\n{buf[0][-800:]}"
            )
        sock.settimeout(min(0.25, rem))
        try:
            chunk = sock.recv(4096)
        except socket.timeout:
            continue
        if not chunk:
            raise RuntimeError(f"serial closed waiting for {needle!r}; tail:\n{buf[0][-800:]}")
        if log is not None:
            log.write(chunk)
        buf[0] += chunk.decode("latin1")


class DesktopConsole:
    """Consume serial markers in order, keeping even a partial next message."""

    def __init__(self, serial, log=None):
        self.serial = serial
        self.log = log
        self.pending = [""]

    def expect(self, marker, timeout=35):
        wait_for(self.serial, self.pending, marker, timeout, log=self.log)
        before, self.pending[0] = self.pending[0].split(marker, 1)
        return before + marker

    def expect_line(self, marker, timeout=35):
        # A move's frame can contain the same focus as the following click.
        return self.expect(marker, timeout) + self.expect("\n", timeout=5)

    def launch(self, shell, timeout=15):
        self.serial.sendall(f"desktop {shell}\n".encode())
        startup = self.expect("desktop-sci: frame ready", timeout)
        mode = "alpenglowed" if shell == "alpenglowed" else "orbit"
        if f"desktop-sci: ready mode={mode}" not in startup.splitlines():
            raise RuntimeError(f"{shell}: missing guest readiness before first frame:\n{startup[-800:]}")


def mon_cmd(mon_sock, cmd):
    mon_sock.sendall((cmd + "\n").encode("ascii"))
    time.sleep(0.35)
    mon_sock.settimeout(0.2)
    try:
        mon_sock.recv(8192)
    except socket.timeout:
        pass


def capture(mon_sock, ppm_path, png_path):
    if ppm_path.exists():
        ppm_path.unlink()
    mon_cmd(mon_sock, f"screendump {ppm_path}")
    for _ in range(40):
        if ppm_path.exists() and ppm_path.stat().st_size > 1000:
            w, h, rgb = load_ppm(ppm_path)
            if len(rgb) == w * h * 3:
                save_png(png_path, w, h, rgb)
                return Frame(w, h, rgb)
        time.sleep(0.1)
    raise RuntimeError(f"screendump did not finish {ppm_path}")


def check_shells(args, short_tiles, pressure=0):
    out_dir = Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    serial_sock_path = out_dir / "serial.sock"
    mon_sock_path = out_dir / "mon.sock"
    for p in (serial_sock_path, mon_sock_path):
        if p.exists():
            p.unlink()

    cmd = [
        args.qemu,
        "-kernel", args.image,
        "-m", "512M",
        "-rtc", "base=2023-12-15T12:00:00",
        "-vga", "std",
        "-display", "none",
        "-no-reboot",
        "-serial", f"unix:{serial_sock_path},server=on,wait=off",
        "-monitor", f"unix:{mon_sock_path},server=on,wait=off",
    ]
    if args.window_probe:
        cmd += ["-d", "int", "-D", str(out_dir / "interrupts.log")]
    proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        for p in (serial_sock_path, mon_sock_path):
            for _ in range(80):
                if p.exists():
                    break
                time.sleep(0.1)
            if not p.exists():
                raise RuntimeError(f"QEMU did not create {p}")

        serial = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        serial.connect(str(serial_sock_path))
        mon = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        mon.connect(str(mon_sock_path))
        time.sleep(0.3)
        mon.settimeout(0.2)
        try:
            mon.recv(4096)
        except socket.timeout:
            pass

        console = DesktopConsole(serial)
        expect = console.expect
        expect("space> ")

        def send_and_wait_frame(payload: bytes, wait_text: str = "desktop-sci: frame done"):
            serial.sendall(payload)
            if wait_text == "space> ":
                return expect(wait_text, timeout=15)
            return console.expect_line(wait_text, timeout=15)

        def key_frame(key, marker, name, ready=None):
            mon_cmd(mon, f"sendkey {key}")
            console.expect_line(marker, timeout=10)
            return shot(name, ready)

        def shot(name, ready=None):
            # Motion and button events can each queue a frame with identical focus.
            deadline = time.monotonic() + 10
            while True:
                frame = capture(mon, out_dir / "frame.ppm", out_dir / f"{name}.png")
                if ready is None or ready(frame):
                    return frame
                if time.monotonic() >= deadline:
                    raise AssertionError(f"expected pixels never appeared in {name}.png")

        pointer = (960, 540)

        def mouse(command, marker="desktop-sci: frame done"):
            mon_cmd(mon, command)
            return console.expect_line(marker, timeout=10)

        def move(x, y):
            nonlocal pointer
            # Let the guest drain long moves before pressing a button mid-flight.
            while pointer != (x, y):
                dx = max(-400, min(400, x - pointer[0]))
                dy = max(-400, min(400, y - pointer[1]))
                mouse(f"mouse_move {dx} {dy}")
                pointer = (pointer[0] + dx, pointer[1] + dy)

        def click(x, y, marker):
            move(x, y)
            mouse("mouse_button 1", marker)
            return mouse("mouse_button 0")

        selected = (228, 228, 231)
        accent = (132, 197, 255)
        if pressure:
            def command(text):
                return send_and_wait_frame(text + b"\n", "space> ")

            # Desktop, four initial clients and Base Converter fill the domains.
            # Leave one spare grant to detect a leak on refused Clocks opens.
            caps = int(re.search(r"caps (0x[0-9a-f]+)", command(b"status"))[1], 16)
            for _ in range(57 - caps):
                if "cap OK" not in command(b"cap"):
                    raise AssertionError('capability check failed')
            for _ in range(58):
                if "total 0x000000000000003a" in command(b"domain"):
                    break
            else:
                raise AssertionError("expected six free domains")
            console.launch("gnome-apps")
            for cycle in range(pressure):
                send_and_wait_frame(b"\x0fbase converter\r", "focus=Base Converter ws=0 placement=0 base=10 value=0")
                reset = shot(f"reset-{cycle}").region(885, 498, 230, 40)
                if cycle == 0:
                    initial = reset
                if reset != initial:
                    raise AssertionError('reset did not restore initial pixels')
                send_and_wait_frame(b"165", "base=10 value=165 ")
                shot(f"changed-{cycle}", lambda f: f.region(885, 498, 230, 40) != initial)
                send_and_wait_frame(b"\x0fclocks\r", "focus=Base Converter ws=0 placement=0 base=10 value=165 ")
                send_and_wait_frame(b"2", "base=10 value=1652 ")
                click(1122, 356, "focus=Settings")
            # A committed buffer still belongs to the client until DRAW returns.
            # Cover Files and Calculator; Monitor lists the fifth window outside it.
            overlap = (610, 380, 500, 115)
            row = (1035, 795, 225, 25)
            frames = (1590, 584, 120, 28)
            stamp = (1321, 103)
            display = (1190, 175, 116, 36)
            trace = out_dir / "interrupts.log"
            for key, failure, digits, previous in ((b"%", "aborted", b"42", "Settings"),
                                                   (b"#", "timed out", b"83", "Calculator")):
                before = shot(f"before-{failure}")
                send_and_wait_frame(b"\x0fbase converter\r", "focus=Base Converter ws=0 placement=0 base=10 value=0")
                opened = shot(f"open-{failure}")
                if opened.region(885, 498, 230, 40) != initial:
                    raise AssertionError('opening Base Converter changed its initial display')
                if opened.region(*row) == before.region(*row):
                    raise AssertionError('opening Base Converter left the row unchanged')
                offset = trace.stat().st_size
                send_and_wait_frame(key, f"window: CPL3 activation {failure}")
                expect("focus=Base Converter", timeout=10)
                failed = shot(f"failed-{failure}")
                with trace.open() as log:
                    log.seek(offset)
                    events = [line for line in log if "cpl=3 IP=001b:000000006e" in line]
                if failure == "aborted":
                    if not any("v=0e e=0004" in line and "CR2=000000006d000040" in line for line in events):
                        raise AssertionError('missing CPL3 page fault at Calculator entry')
                    unavailable = failed.region(*overlap)
                else:
                    if sum("v=20 e=0000 i=0" in line for line in events) < 50:
                        raise AssertionError('fewer than 50 timer interrupts before timeout')
                    if failed.region(*overlap) != unavailable:
                        raise AssertionError('fault and timeout rendered different unavailable states')
                if failed.region(*frames) == opened.region(*frames):
                    raise AssertionError("System Monitor stalled")
                if failed.region(*row) != opened.region(*row):
                    raise AssertionError('failed window changed its row')
                if failed.region(*overlap) == opened.region(*overlap):
                    raise AssertionError('failed window still shows its old contents')
                if b"\xff\x00\xff" * 8 in failed.region(*overlap):
                    raise AssertionError('magenta scratch pixels leaked through the overlap')
                if failed.region(*display) != before.region(*display):
                    raise AssertionError('failure changed the underlying display')
                click(1122, 356, f"focus={previous}")
                restored = shot(f"restored-{failure}")
                if restored.region(*overlap) != before.region(*overlap):
                    raise AssertionError('closing failed window did not restore overlap')
                if restored.region(*row) != before.region(*row):
                    raise AssertionError('closing failed window did not restore row')
                click(1100, 80, "focus=Calculator")
                focused = shot(f"focused-{failure}")
                send_and_wait_frame(b"c" + digits + b"\r", "focus=Calculator")
                result = shot(f"result-{failure}", lambda f: f.region(*display) != focused.region(*display))
                if not focused.getpixel(stamp)[0] == result.getpixel(stamp)[0] == 0xAC:
                    raise AssertionError('Calculator stamp lost its marker')
                if result.getpixel(stamp) <= focused.getpixel(stamp):
                    raise AssertionError('Calculator stamp did not advance')
            send_and_wait_frame(b"\x0fbase converter\r", "focus=Base Converter ws=0 placement=0 base=10 value=0")
            if shot("after-timeout").region(885, 498, 230, 40) != initial:
                raise AssertionError('Base Converter did not reset after timeout')
            print("PASS: CPL3 DRAW fault and timeout, live Monitor, restored overlap and Calculator input")
            send_and_wait_frame(b"\x11", "space> ")
            status = command(b"status")
            if "caps 0x000000000000003f" not in status:
                raise AssertionError('unexpected capability mask', status)
            return status, command(b"snapshot"), command(b"mem")
        if args.window_probe:
            # The probe Calculator stamps its private DRAW count at (w-8, 8).
            # Compare actual content too: omitting the blit would erase it.
            for shell, editor, calc in (
                ("orbit", (920, 96), (1771, 501)),
                ("alpenglowed", (966, 562), (1897, 861)),
            ):
                console.launch(shell)
                pointer = (960, 540)
                if shell == "alpenglowed":
                    send_and_wait_frame(b"text editor\r", "focus=Text Editor")
                    send_and_wait_frame(b"\t" + b"\x08" * 11 + b"calc\r", "focus=Calculator")
                x, y = editor
                cx, cy = calc
                click(x + 220, y + 16, "focus=Text Editor")
                before = shot(f"{shell}-cached")
                stamp = before.getpixel(calc)
                if not (stamp[0] == 0xAC and stamp[2] > 0):
                    raise AssertionError('invalid Calculator draw stamp', (shell, stamp))
                keys = (cx - 330, cy + 96, 320, 100)
                text = (x + 54, y + 34, 300, 60)
                for key in (b"X", b"Y"):
                    send_and_wait_frame(key, "modified=1")
                    after = shot(f"{shell}-typed-{key.decode()}", lambda f: f.region(*text) != before.region(*text))
                    if after.getpixel(calc) != stamp:
                        raise AssertionError(f"{shell}: Editor input redrew Calculator")
                    if not (after.region(*keys) == before.region(*keys) and max(after.region(*keys)) > 150):
                        raise AssertionError('key panel changed or result did not render')
                    before = after
                click(cx - 45, cy + 88, "focus=Calculator")
                focused = shot(f"{shell}-calc-input")
                display = (cx - 150, cy + 4, 130, 72)
                send_and_wait_frame(b"c42\r", "focus=Calculator")
                # A partial presentation can clear the display before the
                # client blit. Require both new content and its DRAW stamp.
                result = shot(f"{shell}-redrawn", lambda f: (
                    f.region(*display) != focused.region(*display) and
                    f.getpixel(calc)[:2] == stamp[:2] and f.getpixel(calc) > focused.getpixel(calc)))
                if not (result.getpixel(calc)[:2] == stamp[:2] and result.getpixel(calc) > focused.getpixel(calc) > stamp):
                    raise AssertionError('unexpected Calculator stamp after input')
                print(f"{shell}: Calculator DRAW {stamp[2]} -> {stamp[2]} after XY -> {result.getpixel(calc)[2]} after input")
                if shell == "alpenglowed":
                    click(1888, 836, "focus=Text Editor")
                    send_and_wait_frame(b"\t" + b"\x08" * 4 + b"?", "window: CPL3 activation aborted")
                send_and_wait_frame(b"\x11", "desktop-sci: exited")
            pointer = (960, 540)
            console.launch("gnome-apps")
            initial = shot("initial").region(1000, 120, 306, 96)
            click(1007, 260, "focus=Calculator")
            send_and_wait_frame(b"7*6\r", "focus=Calculator")
            answer = shot("answer", lambda f: f.region(1000, 120, 306, 96) != initial)
            send_and_wait_frame(b"\x0fclocks\r", "focus=Clocks")
            send_and_wait_frame(b"!", "window: CPL3 activation aborted")
            expect("focus=Clocks", timeout=10)
            shot("orbit-clocks-fault")
            click(1296, 263, "focus=Calculator")
            shot("orbit-sibling-survived", lambda f: f.region(1000, 120, 306, 96) == answer.region(1000, 120, 306, 96))
            send_and_wait_frame(b"\x0fbase converter\r", "focus=Base Converter ws=0 placement=0 base=10 value=0")
            send_and_wait_frame(b"165", "base=10 value=165 ")
            shot("sibling")
            send_and_wait_frame(b"!", "window: CPL3 activation aborted")
            click(1550, 720, "focus=System Monitor")
            serial.sendall(b"c99\r")
            click(1100, 80, "focus=Calculator")
            if shot("refocused").region(1000, 120, 306, 96) != answer.region(1000, 120, 306, 96):
                raise AssertionError('refocusing changed the answer')
            send_and_wait_frame(b"!", "window: CPL3 activation aborted")
            # The abort precedes repaint. A half-cleared framebuffer also loses the result.
            expect("focus=Calculator", timeout=10)
            failed = shot("fault", lambda f: f.region(1190, 180, 116, 36) != answer.region(1190, 180, 116, 36))
            click(1310, 80, "focus=System Monitor")
            send_and_wait_frame(b"\x11", "desktop-sci: exited")
            console.launch("gnome-apps")
            shot("relaunched", lambda f: f.region(1000, 120, 306, 96) == initial)
            pointer = (960, 540)
            click(1007, 260, "focus=Calculator")
            send_and_wait_frame(b"42\r", "focus=Calculator")
            shot("recovered", lambda f: f.region(1190, 180, 116, 36) == answer.region(1190, 180, 116, 36)
                 and f.region(1190, 180, 116, 36) != failed.region(1190, 180, 116, 36))
            # Close a healthy surface, then enter the same SCI via launcher
            # preview. The guest must no longer be able to read its old pool.
            click(1310, 80, "focus=Settings")
            send_and_wait_frame(b"\x0f?", "window: CPL3 activation aborted")
            send_and_wait_frame(b"\x08calculator\r", "focus=Calculator")
            send_and_wait_frame(b"@", "window: CPL3 activation aborted")
            send_and_wait_frame(b"\x11", "desktop-sci: exited")
            console.launch("gnome-apps")
            pointer = (960, 540)
            click(1007, 260, "focus=Calculator")
            send_and_wait_frame(b"#", "window: CPL3 activation timed out")
            expect("focus=Calculator", timeout=10)
            shot("timeout", lambda f: f.region(1000, 120, 306, 96) == failed.region(1000, 120, 306, 96))
            send_and_wait_frame(b"\x0fbase converter\r", "focus=Base Converter")
            send_and_wait_frame(b"165", "base=10 value=165 ")
            send_and_wait_frame(b"\x11", "desktop-sci: exited")
            console.launch("alpenglowed")
            pointer = (960, 540)
            send_and_wait_frame(b"clocks\r", "bar=0 q=6 focus=Clocks")
            send_and_wait_frame(b"!", "window: CPL3 activation aborted")
            expect("focus=Clocks", timeout=10)
            shot("alpenglowed-clocks-fault")
            click(1888, 750, "focus=System Monitor")
            monitor = shot("monitor-before-fault")
            send_and_wait_frame(b"!", "window: CPL3 activation aborted")
            expect("focus=System Monitor", timeout=10)
            shot("monitor-fault", lambda f: f.region(990, 720, 200, 80) != monitor.region(990, 720, 200, 80))
            send_and_wait_frame(b"\t\r", "bar=0 q=6 focus=Clocks")
            shot("alpenglowed-clocks-recovered", lambda f: f.getpixel((1555, 957)) == accent)
            send_and_wait_frame(b"\x11", "desktop-sci: exited")
            console.launch("alpenglowed")
            pointer = (960, 540)
            send_and_wait_frame(b"calendar\r", "month=202312")
            today = shot("alpenglowed-calendar")
            january = key_frame("right", "month=202401", "alpenglowed-calendar-january")
            if today.region(980, 766, 100, 48) == january.region(980, 766, 100, 48):
                raise AssertionError('calendar did not update after jumping to today')
            send_and_wait_frame(b"!", "window: CPL3 activation aborted")
            expect("focus=Calendar", timeout=10)
            click(1888, 750, "focus=System Monitor")
            send_and_wait_frame(b"\t\r", "month=202312")
            shot("calendar-reopened", lambda f: f.region(980, 766, 900, 260) == today.region(980, 766, 900, 260))
            send_and_wait_frame(b"\t" + b"\x08" * 8 + b"graph\r", "focus=Component Graph")
            send_and_wait_frame(b"!", "window: CPL3 activation aborted")
            expect("focus=Component Graph", timeout=10)
            click(1888, 835, "focus=Calendar")
            key_frame("right", "month=202401", "calendar-survived-graph")
            send_and_wait_frame(b"\x11", "desktop-sci: exited")
            console.launch("alpenglowed")
            pointer = (960, 540)
            send_and_wait_frame(b"/README.md\r", "focus=Files")
            send_and_wait_frame(b"\x12", "read=89 scroll=0")
            original = shot("reader-tiled").region(990, 830, 650, 80)
            if max(original) <= 180:
                raise AssertionError('empty original preview')
            for key in (b"!", b"@"):
                send_and_wait_frame(key, "window: CPL3 activation aborted")
                expect("focus=Reader", timeout=10)
                click(1888, 750, "focus=Files")
                send_and_wait_frame(b"\x12", "read=89 scroll=0")
                shot(f"reader-restored-{key[0]}", lambda f: f.region(990, 830, 650, 80) == original)
            send_and_wait_frame(b"\x11", "desktop-sci: exited")
            for shell, search, x, y, close_x in (
                ("orbit", b"\x0ftest.sci\r", 276, 228, 1136),
                ("alpenglowed", b"/test.sci\r", 966, 734, 1888),
            ):
                console.launch(shell)
                pointer = (960, 540)
                send_and_wait_frame(search, "focus=Files ws=0 placement=0 selected=0")
                send_and_wait_frame(b"#", "desktop-sci: refused Files request")
                send_and_wait_frame(b"\r", "hex=0 bytes=40")
                rows = (x + 270, y + 94, 410, 108)
                binary = shot(f"{shell}-hex-binary").region(*rows)
                if max(binary) <= 150:
                    raise AssertionError('empty binary preview')
                for key in (b"!", b"@"):
                    click(x + 90, y + 126, "hex=1 bytes=89")
                    text = shot(f"{shell}-hex-text").region(*rows)
                    if not (text != binary and max(text) > 150):
                        raise AssertionError('text preview missing or identical to binary')
                    click(x + 90, y + 90, "hex=0 bytes=40")
                    shot(f"{shell}-hex-back", lambda f: f.region(*rows) == binary)
                    send_and_wait_frame(key, "window: CPL3 activation aborted")
                    expect("focus=Hex Inspector", timeout=10)
                    shot(f"{shell}-hex-fault", lambda f: max(f.region(*rows)) < 100)
                    click(close_x, y + 16, "focus=Files")
                    send_and_wait_frame(b"\r", "hex=0 bytes=40")
                    shot(f"{shell}-hex-recovered", lambda f: f.region(*rows) == binary)
                click(close_x, y + 16, "focus=Files")
                send_and_wait_frame(b"!" if shell == "orbit" else b"@", "window: CPL3 activation aborted")
                expect("focus=Files", timeout=10)
                send_and_wait_frame(b"\r", "focus=Files")
                click(1082 if shell == "orbit" else 1888, 456 if shell == "orbit" else 64, "focus=")
                send_and_wait_frame(b"\x0fREADME.md\r" if shell == "orbit" else b"\t" + b"\x08" * 9 + b"/README.md\r", "focus=Files")
                send_and_wait_frame(b"\x12", "read=89 scroll=0")
                send_and_wait_frame(b"\x11", "desktop-sci: exited")
            console.launch("alpenglowed")
            pointer = (960, 540)
            send_and_wait_frame(b"tasks\r", "focus=Tasks")
            send_and_wait_frame(b"@#" + b"a" * 48 + b"\r", "focus=Tasks")
            task_row = (1000, 840, 660, 24)
            saved = shot("tasks-saved", lambda f: max(f.region(*task_row)) > 180).region(*task_row)
            send_and_wait_frame(b"!", "window: CPL3 activation aborted")
            expect("focus=Tasks", timeout=10)
            click(1888, 750, "focus=System Monitor")
            send_and_wait_frame(b"\t\r", "focus=Tasks")
            shot("tasks-restored", lambda f: f.region(*task_row) == saved)
            send_and_wait_frame(b"\r", "focus=Tasks")
            send_and_wait_frame(b"\x11", "desktop-sci: exited")
            expect("space> ", timeout=10)
            reply = send_and_wait_frame(b"cat tasks.txt\n", "space> ")
            if not ("[x] " + "a" * 48 in reply and "[ ] " not in reply):
                raise AssertionError('unexpected task after toggle', reply)
            # Seed the target of the forged four-byte filename through the command bar.
            console.launch("alpenglowed")
            command = b"> write term intact"
            send_and_wait_frame(command + b"\r", f"bar=1 q={len(command)} ")
            send_and_wait_frame(b"\x11", "desktop-sci: exited")
            expect("space> ", timeout=10)
            reply = send_and_wait_frame(b"cat term\n", "space> ")
            if "intact" not in reply.splitlines():
                raise AssertionError('missing intact line', reply)
            console.launch("orbit")
            pointer = (960, 540)
            click(180, 165, "focus=Terminal")
            send_and_wait_frame(b"write term.txt safeX\x08\r", "focus=Terminal")
            send_and_wait_frame(b"cat term.txt\r", "focus=Terminal")
            send_and_wait_frame(b"write term.txt split\r", "focus=Terminal")
            send_and_wait_frame(b"write term.txt forged@\r", "focus=Terminal")
            send_and_wait_frame(b"write term.txt interrupted!", "window: CPL3 activation aborted")
            expect("focus=Terminal", timeout=10)
            send_and_wait_frame(b"\x0ftasks\r", "focus=Tasks")
            send_and_wait_frame(b"\r", "focus=Tasks")
            send_and_wait_frame(b"\x11", "desktop-sci: exited")
            expect("space> ", timeout=10)
            reply = send_and_wait_frame(b"cat term.txt\n", "space> ")
            if not ("safe" in reply.splitlines() and "safeX" not in reply and "forged" not in reply):
                raise AssertionError('invalid save changed safe text', reply)
            reply = send_and_wait_frame(b"cat term\n", "space> ")
            if "intact" not in reply.splitlines():
                raise AssertionError('missing intact line', reply)
            reply = send_and_wait_frame(b"cat tasks.txt\n", "space> ")
            if "[ ] " + "a" * 48 not in reply:
                raise AssertionError('task did not return to unchecked state', reply)
            for mode, shell, search, x, y, close_x, switch_x, target in (
                (0, "orbit", b"\x0fsettings\r", 396, 228, 1236, 1050, "alpenglowed"),
                (1, "alpenglowed", b"settings\r", 966, 734, 1888, 1330, "orbit"),
            ):
                console.launch(shell)
                pointer = (960, 540)
                send_and_wait_frame(search, "focus=Settings")
                title = (x + 222, y + 48, 145, 34)
                initial = shot(f"{shell}-settings").region(*title)
                if max(initial) <= 180:
                    raise AssertionError('initial content is blank')
                for key, px, py in ((b"@", x + 204, y + 90), (b"#", switch_x, y + 156)):
                    send_and_wait_frame(key, f"m={mode} ov=0")
                    click(px, py, "desktop-sci: refused Settings request")
                    shot(f"{shell}-refused-{key[0]}", lambda f: f.region(*title) == initial)
                click(x + 60, y + 70, "focus=Settings")
                shot(f"{shell}-settings-appearance", lambda f: f.region(*title) != initial)
                send_and_wait_frame(b"!", "window: CPL3 activation aborted")
                expect("focus=Settings", timeout=10)
                shot(f"{shell}-settings-fault", lambda f: max(f.region(*title)) < 100)
                click(close_x, y + 16, "desktop-sci: frame done")
                send_and_wait_frame(b"\t\r" if mode else search, "focus=Settings")
                shot(f"{shell}-settings-restored", lambda f: f.region(*title) == initial)
                click(switch_x, y + 156, f"desktop-sci: switched mode={target}")
                send_and_wait_frame(b"\x11", "desktop-sci: exited")
            for shell, search, x, y, save_x, save_y, close_x in (
                ("orbit", b"\x0ftext editor\r", 920, 96, 1650, 552, 1660),
                ("alpenglowed", b"text editor\r", 966, 734, 1870, 1054, 1888),
            ):
                send_and_wait_frame(b"write notes.txt seed\n", "written")
                console.launch(shell)
                pointer = (960, 540)
                send_and_wait_frame(search, "modified=0 bytes=4")
                send_and_wait_frame(b"%", "modified=1 bytes=5")
                key_frame("right", "focus=Text Editor", f"{shell}-editor-a")
                key_frame("right", "focus=Text Editor", f"{shell}-editor-utf8")
                send_and_wait_frame(b"\x08", "modified=1 bytes=3")
                click(save_x, save_y, "modified=0 bytes=3")
                send_and_wait_frame(b"X", "modified=1 bytes=4")
                send_and_wait_frame(b"@", "desktop-sci: refused editor save")
                send_and_wait_frame(b"$\x13", "desktop-sci: refused editor save")
                send_and_wait_frame(b"#\x13", "desktop-sci: refused editor save")
                shot(f"{shell}-editor-draft", lambda f: max(f.region(x + 58, y + 38, 50, 22)) > 180)
                send_and_wait_frame(b"!", "window: CPL3 activation aborted")
                expect("focus=Text Editor", timeout=10)
                center = x + (380 if shell == "orbit" else 471)
                shot(f"{shell}-editor-fault", lambda f: max(f.region(x + 58, y + 38, 50, 22)) < 100
                     and max(f.region(center - 50, y + 58, 100, 24)) > 120)
                click(close_x, y + 16, "desktop-sci: frame done")
                send_and_wait_frame(b"\t\r" if shell == "alpenglowed" else search, "modified=0 bytes=3")
                rx, ry = (442, 210) if shell == "orbit" else (x, y)
                shot(f"{shell}-editor-restored", lambda f: max(f.region(rx + 62, ry + 38, 26, 22)) > 180)
                send_and_wait_frame(b"\x11", "desktop-sci: exited")
                expect("space> ", timeout=10)
                reply = send_and_wait_frame(b"cat notes.txt\n", "space> ")
                if not ("abc" in reply and "aXbc" not in reply):
                    raise AssertionError('unexpected editor insertion', reply)
            console.launch("orbit")
            pointer = (960, 540)
            send_and_wait_frame(b"\x0ftext editor\rZ", "modified=1 bytes=4")
            click(180, 165, "focus=Terminal")
            send_and_wait_frame(b"write notes.txt xyz\r", "focus=Terminal")
            send_and_wait_frame(b"\x0ftext editor\r\x13", "desktop-sci: editor file changed")
            expect("modified=1 bytes=4", timeout=10)
            shot("editor-stale")
            send_and_wait_frame(b"\x11", "desktop-sci: exited")
            expect("space> ", timeout=10)
            reply = send_and_wait_frame(b"cat notes.txt\n", "space> ")
            if not ("xyz" in reply and "Zabc" not in reply):
                raise AssertionError('unexpected editor replacement', reply)
            trace = (out_dir / "interrupts.log").read_text()
            if sum("v=0e e=0004 i=0 cpl=3 IP=001b:0000000063" in line and "CR2=0000000065000040" in line
                       for line in trace.splitlines()) != 2:
                raise AssertionError("expected editor denial in both shells")
            for error, address in (("0007", "40009000"), ("0004", "65000040")):
                if not any(f"v=0e e={error} i=0 cpl=3 IP=001b:0000000064" in line and f"CR2=00000000{address}" in line
                           for line in trace.splitlines()):
                    raise AssertionError(f"missing Files denial at {address}")
            if not any("v=0e e=0004 i=0 cpl=3 IP=001b:0000000065" in line and "CR2=0000000067000040" in line
                       for line in trace.splitlines()):
                raise AssertionError("Terminal could read Tasks text")
            if not any("v=0e e=0004 i=0 cpl=3 IP=001b:0000000067" in line and "CR2=0000000068000040" in line
                       for line in trace.splitlines()):
                raise AssertionError("Tasks could read Monitor text")
            if sum("v=0e e=0004 i=0 cpl=3 IP=001b:0000000066" in line and "CR2=0000000068000040" in line
                       for line in trace.splitlines()) < 2:
                raise AssertionError('unexpected editor page fault count')
            if not any("v=0e e=0004 i=0 cpl=3 IP=001b:0000000068" in line and "CR2=000000006f000040" in line
                       for line in trace.splitlines()):
                raise AssertionError("System Monitor could read Clocks text")
            for error, address in (("0007", "40009000"), ("0004", "6b000040")):
                if sum(f"v=0e e={error} i=0 cpl=3 IP=001b:0000000069" in line and f"CR2=00000000{address}" in line
                           for line in trace.splitlines()) != 2:
                    raise AssertionError(f"expected Hex denial at {address} in both shells")
            if not any("v=0e e=0004 i=0 cpl=3 IP=001b:000000006a" in line and "CR2=000000006c000040" in line
                       for line in trace.splitlines()):
                raise AssertionError("Component Graph could read Calendar text")
            if not any("v=0e e=0004 i=0 cpl=3 IP=001b:000000006c" in line and "CR2=000000006f000040" in line
                       for line in trace.splitlines()):
                raise AssertionError("Calendar could read Clocks text")
            for error, address in (("0007", "40009000"), ("0004", "6d000040")):
                if not any(f"v=0e e={error} i=0 cpl=3 IP=001b:000000006b" in line and f"CR2=00000000{address}" in line
                           for line in trace.splitlines()):
                    raise AssertionError(f"missing Reader fault at {address}")
            if sum("v=0e e=0004 i=0 cpl=3 IP=001b:000000006f" in line and "CR2=000000006d000040" in line
                       for line in trace.splitlines()) != 2:
                raise AssertionError("expected Clocks sibling denial in both shells")
            if not any("v=0e e=0005 i=0 cpl=3 IP=001b:000000006d" in line and "CR2=0000000000100000" in line
                       for line in trace.splitlines()):
                raise AssertionError("missing user protection fault at supervisor trampoline")
            if sum("v=0e e=0004 i=0 cpl=3 IP=001b:000000006d" in line and "CR2=0000000070001000" in line
                       for line in trace.splitlines()) != 2:
                raise AssertionError("expected stale Calculator pixel denial in both shells")
            if not any("v=0e e=0004 i=0 cpl=3 IP=001b:000000006e" in line and "CR2=000000006d000040" in line
                       for line in trace.splitlines()):
                raise AssertionError("Base Converter could read Calculator text")
            print("PASS: focus, CPL3 sibling and supervisor denial, recovery, stale pixel denial, oversized damage refusal and timeout containment")
            return
        if short_tiles:
            send_and_wait_frame(b"write tasks.txt keep-my-text\n", "written")
            # Each first search gets the short third tile in the right column.
            console.launch("alpenglowed")
            send_and_wait_frame(b"clocks\r", "bar=0 q=6 focus=Clocks")
            idle = shot("alpenglowed-clocks")
            if idle.getpixel((1555, 957)) != accent:
                raise AssertionError('idle accent pixel mismatch')
            label = idle.region(1570, 946, 54, 22)
            zero = idle.region(1575, 875, 175, 44)
            click(1555, 957, "focus=Clocks")
            shot("alpenglowed-running", lambda f: (
                f.region(1570, 946, 54, 22) != label and f.region(1575, 875, 175, 44) != zero))
            click(1555, 957, "focus=Clocks")
            paused = shot("alpenglowed-paused", lambda f: (
                f.region(1570, 946, 54, 22) == label and f.region(1575, 875, 175, 44) != zero))
            move(1520, 957)
            if shot("alpenglowed-held").region(1575, 875, 175, 44) != paused.region(1575, 875, 175, 44):
                raise AssertionError('held window changed while paused')
            click(1765, 957, "focus=Clocks")
            shot("alpenglowed-reset", lambda f: f.region(1575, 875, 175, 44) == zero)
            click(1555, 957, "focus=Clocks")
            shot("alpenglowed-restarted", lambda f: f.region(1575, 875, 175, 44) != zero)
            click(1888, 750, "focus=System Monitor")
            send_and_wait_frame(b"\t\r", "bar=0 q=6 focus=Clocks")
            shot("alpenglowed-clocks-reopened", lambda f: (
                f.region(1570, 946, 54, 22) == label and f.region(1575, 875, 175, 44) == zero))
            send_and_wait_frame(b"\x11", "desktop-sci: exited")

            console.launch("alpenglowed")
            send_and_wait_frame(b"graph\r", "bar=0 q=5 focus=Component Graph")
            before = shot("alpenglowed-graph-before")
            # Open a window beside the graph, then close it without leaving the desktop.
            send_and_wait_frame(b"\t" + b"\x08" * 5 + b"calc\r", "bar=0 q=4 focus=Calculator")
            loaded = shot("alpenglowed-graph-loaded")
            # Retiling moves the graph up 172 px. The object and domain stay
            # fixed, but the waiting window no longer shows the exited state.
            # Graph and Clocks stay fixed above Calculator.
            if loaded.region(986, 638, 897, 54) != before.region(986, 810, 897, 54):
                raise AssertionError('retile changed graph header')
            if loaded.region(986, 702, 819, 22) != before.region(986, 874, 819, 22):
                raise AssertionError('retile changed graph identity')
            if not max(loaded.region(1805, 702, 80, 22)) > 180 > max(before.region(1805, 874, 80, 22)):
                raise AssertionError('waiting graph row did not update its state')
            pointer = (960, 540)
            click(1888, 835, "focus=Component Graph")
            closed = shot("alpenglowed-graph-closed")
            if closed.region(986, 808, 897, 160) != before.region(986, 808, 897, 160):
                raise AssertionError('closing Calculator did not restore graph')
            send_and_wait_frame(b"\x11", "desktop-sci: exited")
            expect("space> ", timeout=10)
            for app in ("clock", "sysinfo", "clock"):
                send_and_wait_frame(f"runapp {app}\n".encode(), f"runapp: app-{app} returned")
            console.launch("alpenglowed")
            send_and_wait_frame(b"graph\r", "bar=0 q=5 focus=Component Graph")
            graph = shot("alpenglowed-graph")

            def name(frame, row):
                return frame.region(1290, 810 + row * 32, 160, 22)

            def state(frame, row):
                return frame.region(1805, 810 + row * 32, 80, 22)

            # Ephemeral runs leave no rows. The six retained window domains
            # survive; the desktop reuses its domain with a new object ID.
            if not (max(name(before, 0)) > 180 and name(before, 0) != name(before, 6)):
                raise AssertionError('graph names are missing or identical')
            if before.region(986, 810, 570, 22) != graph.region(986, 810, 570, 22):
                raise AssertionError('retained graph identity changed')
            if not state(before, 0) == state(graph, 0) != state(graph, 6):
                raise AssertionError('unexpected retained or desktop state')
            if before.region(986, 842, 897, 150) != graph.region(986, 842, 897, 150):
                raise AssertionError('retained graph rows changed')
            if before.region(986, 1002, 220, 22) != graph.region(986, 1002, 220, 22):
                raise AssertionError('desktop domain changed')
            if before.region(1210, 1002, 70, 22) == graph.region(1210, 1002, 70, 22):
                raise AssertionError('desktop object ID was reused')
            if not (name(before, 6) == name(graph, 6) and state(before, 6) == state(graph, 6)):
                raise AssertionError('desktop name or state changed')
            if not max(before.region(1560, 810, 100, 22)) > 100 > max(graph.region(1560, 810, 100, 22)):
                raise AssertionError('old graph selection remained visible')
            if not max(graph.region(1560, 1002, 100, 22)) > 100 > max(before.region(1560, 1002, 100, 22)):
                raise AssertionError('new graph selection is missing')
            down = key_frame("down", "focus=Component Graph", "graph-down")
            if name(down, 0) != name(graph, 1):
                raise AssertionError('graph did not scroll down one row')
            up = key_frame("up", "focus=Component Graph", "graph-up")
            if name(up, 0) != name(graph, 0):
                raise AssertionError('graph did not scroll back to the first row')
            send_and_wait_frame(b"\x11", "desktop-sci: exited")
            expect("space> ", timeout=10)
            reply = send_and_wait_frame(b"cat tasks.txt\n", "space> ")
            if "keep-my-text" not in reply:
                raise AssertionError('editor text lost', reply)

            # The same 4096-byte prefix must render identically. Only the
            # longer saved file should add the partial label to the footer.
            console.launch("orbit")
            pointer = (960, 540)
            for size, payload in ((4096, b"123456789abcdef\r" * 256), (4097, b"Z")):
                send_and_wait_frame(b"\x0ftext editor\r", "focus=Text Editor")
                send_and_wait_frame(payload, f"modified=1 bytes={size}")
                send_and_wait_frame(b"\x13", f"modified=0 bytes={size}")
                send_and_wait_frame(b"\x0fnotes.txt\r", "focus=Files")
                send_and_wait_frame(b"\x12", "read=4096 scroll=0")
                frame = shot(f"reader-{size}")
                if size == 4096:
                    body = frame.region(575, 340, 175, 370)
                    if not (max(body) > 180 and max(frame.region(658, 741, 40, 16)) < 80):
                        raise AssertionError('unexpected initial body or indicator pixels')
                    key_frame("down", "read=4096 scroll=1", "reader-down")
                    click(1295, 266, "focus=Files")
                else:
                    if frame.region(575, 340, 175, 370) != body:
                        raise AssertionError('body changed unexpectedly')
                    if max(frame.region(658, 741, 40, 16)) <= 100:
                        raise AssertionError('indicator missing after input')
            # Both clients map the same virtual address. Replacing and then
            # revoking Hex's shorter snapshot must leave Reader's copy intact.
            send_and_wait_frame(b"\x0fhex inspector\r", "hex=0 bytes=40")
            click(220, 288, "hex=3 bytes=512")
            large = shot("hex-limit")
            if max(large.region(415, 320, 260, 100)) <= 150:
                raise AssertionError('large view is blank')
            click(1000, 108, "read=4096 scroll=0")
            shot("reader-after-hex", lambda f: f.region(575, 340, 175, 370) == body)
            send_and_wait_frame(b"\x11", "desktop-sci: exited")
            serial.close()
            mon.close()
            return

        print("[1/7] Booted standard.bin to shell")
        # First launch creates README.md. Supply the next Files entry ourselves
        # and exercise five desktop launches in the same boot.
        console.launch("orbit")
        # A presented frame can contain an unavailable client. Require a Files
        # action and the Reader's snapshot before accepting this cold launch.
        send_and_wait_frame(b"\x0fREADME.md\r", "focus=Files ws=0 placement=0 selected=1 ")
        send_and_wait_frame(b"\x12", "focus=Reader ws=0 placement=0 read=89 scroll=0 ")
        send_and_wait_frame(b"\x11", "desktop-sci: exited")
        expect("space> ", timeout=10)
        send_and_wait_frame(b"write fixture.txt sample\n", "written")
        # Launch Orbit desktop
        console.launch("orbit", timeout=25)
        time.sleep(0.15)
        img_gnome = capture(mon, out_dir / "frame.ppm", out_dir / "gnome-desktop.png")
        if img_gnome.size != (1920, 1080):
            raise AssertionError(f"unexpected size {img_gnome.size}")
        check_top_bar(img_gnome)
        check_terminal_header(img_gnome, 90, 96, 760, 32)
        print("[2/7] Captured Orbit desktop (1920x1080)")

        # Orbit Activities Overview (Ctrl+O)
        send_and_wait_frame(b"\x0f", "m=0 ov=1 qs=0 cal=0")
        expect("desktop-sci: motion anim=0 appdraw=0", timeout=10)
        img_ov = capture(mon, out_dir / "frame.ppm", out_dir / "gnome-overview.png")
        if not (img_ov.getpixel((200, 100))[0] < 20 and img_ov.getpixel((200, 100)) != img_gnome.getpixel((200, 100))):
            raise AssertionError("Overview backdrop mismatch")
        print("[3/7] Captured Orbit Activities Overview + Dash")

        # Orbit Show Apps (Ctrl+A)
        send_and_wait_frame(b"\x01", "m=0 ov=1 qs=0 cal=0")
        if shot("gnome-appgrid").region(400, 220, 1120, 600) == img_ov.region(400, 220, 1120, 600):
            raise AssertionError('opening the app grid did not change the overview')
        send_and_wait_frame(b"\x01", "m=0 ov=1 qs=0 cal=0")

        # Live inline math search inside Orbit Overview
        send_and_wait_frame(b"24*7+12", "m=0 ov=1 qs=0 cal=0 bar=1 q=7")
        capture(mon, out_dir / "frame.ppm", out_dir / "gnome-overview-search.png")
        # Clear overview via Escape
        send_and_wait_frame(b"\x1b", "m=0 ov=0 qs=0 cal=0")

        # Orbit Overview search: empty state, keyboard Down selection -> Text Editor,
        # live SpaciousFS save, pointer SpaciousFS file open, and Overview preview click-to-focus.
        send_and_wait_frame(b"\x0fzzzz", "ov=1 qs=0 cal=0 bar=1 q=4")
        capture(mon, out_dir / "frame.ppm", out_dir / "gnome-empty.png")
        send_and_wait_frame(b"\r\x08\x08\x08\x08te", "ov=1 qs=0 cal=0 bar=1 q=2")
        mon_cmd(mon, "sendkey down")
        expect("ov=1 qs=0 cal=0 bar=1 q=2", timeout=5.0)
        # Both results share the same query marker. Wait for the Down frame.
        shot("gnome-selected", lambda f: f.getpixel((960, 212)) == (66, 66, 72))
        send_and_wait_frame(b"\r", "ov=0 qs=0 cal=0 bar=1 q=0 focus=Text Editor")
        move(860, 400)
        new = shot("editor-new")
        if new.getpixel((1400, 145)) != (41, 41, 46):
            raise AssertionError("first line should follow the tab strip")
        send_and_wait_frame(b"Field notes\r\rMorning light on the ridge\rCloud cover low over the valley\r\rtwo wrds", "modified=1 bytes=81")
        click(1029, 256, "focus=Text Editor")  # after the w on line six
        move(860, 400)
        send_and_wait_frame(b"oX", "modified=1 bytes=83")
        key_frame("left", "focus=Text Editor", "editor-left")
        modified = key_frame("delete", "modified=1 bytes=82", "editor-modified")
        above = key_frame("up", "focus=Text Editor", "editor-up")
        if above.getpixel((1400, 256)) == modified.getpixel((1400, 256)):
            raise AssertionError('modified view did not update the expected pixel')
        key_frame("down", "focus=Text Editor", "editor-down")
        key_frame("end", "focus=Text Editor", "editor-end")
        send_and_wait_frame(b"\x0fREADME.md\r", "focus=Files ws=0 placement=0 selected=1")
        preview = shot("files-edit")
        # README has three lines. The last two wrap, leaving Settings on row five.
        if not any(preview.getpixel((x, y))[0] > 150 for x in range(798, 880) for y in range(681, 701)):
            raise AssertionError("clipped preview")
        idle, lit = (65, 65, 71), (228, 228, 231)
        ctrl, letter, enter = (815, 495), (850, 495), (934, 495)
        if not all(preview.getpixel(pt) == idle for pt in (ctrl, letter, enter)):
            raise AssertionError('preview shows active keys')
        mon_cmd(mon, "sendkey ctrl 2000")
        held = shot("files-ctrl", lambda f: f.getpixel(ctrl) == lit)
        if held.getpixel(letter) != idle:
            raise AssertionError('released letter key stayed active')
        shot("files-release", lambda f: f.getpixel(ctrl) == idle)
        move(890, 502)
        edit = shot("files-edit-hover", lambda f: f.getpixel(enter) == lit)
        if edit.getpixel(ctrl) != idle:
            raise AssertionError('control key stayed active while editing')
        move(780, 502)
        read = shot("files-read-hover", lambda f: f.getpixel(letter) == lit)
        if not (read.getpixel(ctrl) == lit and read.getpixel(enter) == idle):
            raise AssertionError('incorrect control or enter state while reading')
        click(926, 502, "modified=0 bytes=89")
        click(965, 111, "modified=1 bytes=82")
        send_and_wait_frame(b"\x0fREADME.md\r", "focus=Files ws=0 placement=0 selected=1")
        opened = send_and_wait_frame(b"\r", "focus=Text Editor ws=0 placement=0 modified=0 bytes=89 ")
        # Orbit repaints the tabs during focus motion. Wait for the selected
        # README.md label through its extension, not just the document bytes.
        if " anim=1 " in opened.splitlines()[-1]:
            expect("desktop-sci: motion anim=0 ", timeout=10)
        shot("editor-readme", lambda f: all(max(f.region(x, 108, 18, 12)) > 200
                                            for x in (1076, 1104, 1134)))
        click(965, 111, "modified=1 bytes=82")
        send_and_wait_frame(b"\x0e", "modified=0 bytes=89")
        send_and_wait_frame(b"\x10", "modified=1 bytes=82")
        move(860, 400)
        if shot("editor-tabs").getpixel((1614, 546)) != idle:
            raise AssertionError('editor tab key did not return to idle')
        move(1650, 552)
        shot("editor-save-hover", lambda f: f.getpixel((1614, 546)) == lit)
        move(860, 400)
        send_and_wait_frame(b"\x13", "modified=0 bytes=82")
        saved = capture(mon, out_dir / "frame.ppm", out_dir / "editor-saved.png")
        if saved.getpixel((1614, 546)) in (idle, lit):
            raise AssertionError('saved state looks idle or pressed')
        if saved.region(930, 100, 130, 26) == modified.region(930, 100, 130, 26):
            raise AssertionError("unchanged file tab")
        send_and_wait_frame(b"\x0fnotes.txt", "ov=1 qs=0 cal=0 bar=1 q=9")
        capture(mon, out_dir / "frame.ppm", out_dir / "gnome-file.png")
        click(960, 160, "ov=0 qs=0 cal=0 bar=1 q=0 focus=Files")
        capture(mon, out_dir / "frame.ppm", out_dir / "gnome-file-open.png")

        # Select Terminal by its Overview preview card, not the previously focused Files.
        send_and_wait_frame(b"\x0f", "ov=1 qs=0 cal=0 bar=1 q=0 focus=Files")
        click(660, 300, "ov=0 qs=0 cal=0 bar=1 q=0 focus=Terminal")
        original = capture(mon, out_dir / "frame.ppm", out_dir / "gnome-preview-focus.png")
        header = original.getpixel((175, 108))
        for key, mode, left, right in [("left", 2, True, False), ("right", 3, False, True),
                                       ("up", 1, True, True), ("down", 0, False, False)]:
            frame = key_frame(f"meta_l-{key}", f"focus=Terminal ws=0 placement={mode}", f"gnome-{key}")
            if (frame.getpixel((175, 44)) != original.getpixel((175, 44))) != left:
                raise AssertionError('left tab indicator mismatch')
            if (frame.getpixel((1575, 44)) != original.getpixel((1575, 44))) != right:
                raise AssertionError('right tab indicator mismatch')
        if frame.getpixel((175, 108)) != header:
            raise AssertionError("floating header not restored")

        key_frame("meta_l", "ov=1", "gnome-super")
        click(943, 888, "ws=1")
        empty = shot("gnome-workspace", lambda f: f.getpixel((938, 888)) == img_ov.getpixel((908, 888)))
        if empty.getpixel((908, 888)) == img_ov.getpixel((908, 888)):
            raise AssertionError('empty view did not replace overview pixels')
        key_frame("left", "focus=Terminal ws=0", "gnome-workspace-return")
        send_and_wait_frame(b"\x1b", "ov=0 qs=0 cal=0")

        # Keep the pointer outside the stopwatch readout and button label.
        send_and_wait_frame(b"open clock\r", "focus=Clocks")
        clock = shot("gnome-clocks")
        click(920, 597, "focus=Clocks")
        shot("gnome-clocks-running", lambda f: (
            f.region(1070, 585, 60, 28) == clock.region(1070, 585, 60, 28) and
            f.region(945, 585, 60, 28) != clock.region(945, 585, 60, 28) and
            f.region(950, 514, 175, 40) != clock.region(950, 514, 175, 40)
        ))
        click(920, 597, "focus=Clocks")
        paused = shot("gnome-clocks-paused", lambda f: (
            f.region(945, 585, 60, 28) == clock.region(945, 585, 60, 28) and
            f.region(950, 514, 175, 40) != clock.region(950, 514, 175, 40)))
        move(900, 597)
        if shot("gnome-clocks-held").region(950, 514, 175, 40) != paused.region(950, 514, 175, 40):
            raise AssertionError('held clock changed while paused')
        click(1150, 597, "focus=Clocks")
        reset = shot("gnome-clocks-reset", lambda f: f.region(940, 510, 200, 110) == clock.region(940, 510, 200, 110))
        buttons = reset.region(880, 580, 220, 40)
        move(850, 260)
        mouse("mouse_button 1")
        move(930, 320)
        shot("gnome-clocks-drag-preview", lambda f: f.region(960, 640, 220, 40) == buttons)
        key_frame("esc", "focus=Clocks", "gnome-clocks-drag-cancel")
        move(970, 340)
        mouse("mouse_button 0")
        shot("gnome-clocks-drag-restored", lambda f: f.region(880, 580, 220, 40) == buttons)
        move(850, 260)
        mouse("mouse_button 1")
        move(930, 320)
        mouse("mouse_button 0")
        shot("gnome-clocks-dragged", lambda f: f.region(960, 640, 220, 40) == buttons)
        # Searching from another workspace must restore the same dragged window.
        click(1316, 323, "focus=Terminal ws=0")
        key_frame("meta_l", "ov=1", "gnome-minimized-overview")
        click(943, 888, "q=0 ws=1")
        send_and_wait_frame(b"clock\r", "focus=Clocks ws=0 placement=0")
        shot("gnome-clocks-restored", lambda f: f.region(960, 640, 220, 40) == reset.region(880, 580, 220, 40))
        click(1000, 657, "focus=Clocks")
        shot("gnome-clocks-restarted", lambda f: f.region(1030, 574, 175, 40) != reset.region(950, 514, 175, 40))
        click(1376, 323, "focus=Terminal")
        # Reusing the closed slot must reset both position and stopwatch.
        send_and_wait_frame(b"open clock\r", "focus=Clocks ws=0 placement=0")
        shot("gnome-clocks-reopened", lambda f: f.region(880, 510, 220, 110) == reset.region(880, 510, 220, 110))
        click(1296, 263, "focus=Terminal")
        click(70, 16, "m=0 ov=1")
        key_frame("esc", "m=0 ov=0", "gnome-dismissed")
        click(960, 16, "m=0 ov=0 qs=0 cal=1")
        click(200, 500, "m=0 ov=0 qs=0 cal=0")

        # Orbit Quick Settings Popover (Ctrl+K)
        send_and_wait_frame(b"\x0b", "m=0 ov=0 qs=1 cal=0")
        expect("desktop-sci: motion anim=0 appdraw=0", timeout=10)
        img_qs = capture(mon, out_dir / "frame.ppm", out_dir / "gnome-quick-settings.png")
        if not (img_qs.getpixel((1560, 56)) != img_gnome.getpixel((1560, 56)) and 36 <= img_qs.getpixel((1560, 56))[0] <= 51):
            raise AssertionError("Quick Settings card mismatch")
        print("[4/7] Captured Orbit Quick Settings popover")

        # Orbit calendar and session counts (Ctrl+L)
        send_and_wait_frame(b"\x0c", "m=0 ov=0 qs=0 cal=1")
        expect("desktop-sci: motion anim=0 appdraw=0", timeout=10)
        capture(mon, out_dir / "frame.ppm", out_dir / "gnome-calendar.png")
        print("[5/7] Captured Orbit calendar and session counts")

        # Only Settings can switch a running session. Neither legacy shortcut should.
        send_and_wait_frame(b"\x1b", "m=0 ov=0 qs=0 cal=0")
        mon_cmd(mon, "sendkey f6")
        send_and_wait_frame(b"\x07\x0fsettings\r", "m=0 ov=0 qs=0 cal=0 bar=1 q=0 focus=Settings")
        capture(mon, out_dir / "frame.ppm", out_dir / "gnome-settings.png")
        click(460, 300, "focus=Settings")
        graphite = shot("appearance-graphite", lambda f: f.getpixel((900, 349)) == selected)
        for name, y, terminal in [("lunar", 397, (8, 8, 10)), ("dusk", 445, (32, 32, 38))]:
            click(800, y, "focus=Settings")
            preset = shot("appearance-" + name, lambda f: f.getpixel((900, y)) == selected
                          and f.getpixel((110, 390)) == terminal)
            if preset.getpixel((900, 349)) == selected:
                raise AssertionError('preset remained selected')
            if preset.region(1700, 150, 210, 230) == graphite.region(1700, 150, 210, 230):
                raise AssertionError('preset preview did not change')
            send_and_wait_frame(b"\x0f", "ov=1")
            click(943, 888, "ws=1")
            key_frame("esc", "ov=0 qs=0 cal=0 bar=1 q=0 ws=1", "wallpaper-" + name)
            send_and_wait_frame(b"\x0fsettings\r", "focus=Settings ws=0")
        # Cycling from Dusk in Quick Settings restores Graphite and its accent.
        send_and_wait_frame(b"\x0b", "qs=1")
        click(1810, 276, "qs=1")
        send_and_wait_frame(b"\x1b", "qs=0")
        move(460, 345)
        shot("appearance-reset", lambda f: f.getpixel((900, 349)) == selected and
             f.region(1700, 150, 210, 230) == graphite.region(1700, 150, 210, 230))
        click(460, 345, "focus=Settings")
        switched = click(1050, 400, "desktop-sci: switched mode=alpenglowed")
        if "desktop-sci: frame done m=1 ov=0 qs=0 cal=0 bar=1" not in switched:
            raise AssertionError('unexpected desktop frame state', switched)
        # A second repaint can still be drawing the tiles. Wait for the search caret.
        img_alp = shot("alpenglowed-bar", lambda f: f.getpixel((605, 305))[0] > 180)
        if img_alp.getpixel((960, 500)) == img_gnome.getpixel((960, 500)):
            raise AssertionError("Alpenglowed did not repaint")
        check_top_bar(img_alp)
        print("[6/7] Switched live to Alpenglowed & captured Command Bar")

        # Alpenglowed command bar scrolling past 8 visible rows + empty state
        key_frame("up", "selection=14 ws=0", "alpenglowed-last")
        key_frame("down", "selection=0 ws=0", "alpenglowed-first")
        for index in range(1, 9):
            mon_cmd(mon, "sendkey down")
            expect(f"selection={index}", timeout=5)
        shot("alpenglowed-scroll", lambda f: f.getpixel((600, 644)) == (55, 55, 61) != f.getpixel((600, 604)))
        send_and_wait_frame(b"zzz", "bar=1 q=3")
        capture(mon, out_dir / "frame.ppm", out_dir / "alpenglowed-empty.png")
        send_and_wait_frame(b"\x08\x08\x08", "bar=1 q=0")
        send_and_wait_frame(b"/notes", "bar=1 q=6")
        capture(mon, out_dir / "frame.ppm", out_dir / "alpenglowed-file.png")
        send_and_wait_frame(b"\x08" * 6, "bar=1 q=0")

        # Live inline math inside Alpenglowed Command Bar
        send_and_wait_frame(b"24*7+12", "m=1 ov=0 qs=0 cal=0 bar=1 q=7")
        capture(mon, out_dir / "frame.ppm", out_dir / "alpenglowed-calc.png")

        # Clear query and test inline shell "> mem" + Enter
        send_and_wait_frame(b"\x08" * 7 + b"> mem\r", "m=1 ov=0 qs=0 cal=0 bar=1 q=5")
        capture(mon, out_dir / "frame.ppm", out_dir / "alpenglowed-shell.png")

        # Dismiss Alpenglowed Command Bar (Esc) -> 2-Column Tiled Workspace
        send_and_wait_frame(b"\x1b", "m=1 ov=0 qs=0 cal=0 bar=0")
        expect("desktop-sci: motion anim=0 appdraw=0", timeout=10)
        tiled = capture(mon, out_dir / "frame.ppm", out_dir / "alpenglowed-tiled.png")
        check_terminal_header(tiled, 14, 46, 939, 32)
        # Three visible rows out of four. Moving off the last item scrolls
        # back to the first page without changing the directory count.
        click(1220, 232, "focus=Files ws=0 placement=0 selected=3")
        first_page = key_frame("up", "selected=2", "files-first-page")
        last_page = key_frame("down", "selected=3", "files-last-page")
        if first_page.region(1794, 96, 84, 24) == last_page.region(1794, 96, 84, 24):
            raise AssertionError("missing visible file range")
        click(1736, 108, "modified=0 bytes=82")
        shot("alpenglowed-edit")
        wide = key_frame("meta_l-right", "split=60", "alpenglowed-wide")
        if not wide.getpixel((1050, 250)) == tiled.getpixel((750, 250)) != tiled.getpixel((1050, 250)):
            raise AssertionError('wide layout does not match the tiled reference')
        key_frame("meta_l-left", "split=50", "alpenglowed-balanced")
        narrow = key_frame("meta_l-left", "split=40", "alpenglowed-narrow")
        if narrow.getpixel((850, 250)) == tiled.getpixel((850, 250)):
            raise AssertionError('narrow layout did not change')

        click(56, 16, "ws=1")
        second = shot("alpenglowed-workspace")
        # Sample left of the pointer, which overlaps the underline.
        if not second.getpixel((48, 30)) == tiled.getpixel((16, 30)) == accent:
            raise AssertionError('unexpected second window accent')
        if second.getpixel((24, 30)) == tiled.getpixel((24, 30)):
            raise AssertionError('second window did not change the title pixel')
        click(24, 16, "ws=0")
        click(1868, 16, "bar=1")
        click(1868, 16, "bar=0")

        # Escape dismisses the bar. Ctrl+Q returns to the serial shell.
        key_frame("tab", "m=1 ov=0 qs=0 cal=0 bar=1", "alpenglowed-reopened")
        key_frame("esc", "m=1 ov=0 qs=0 cal=0 bar=0", "alpenglowed-dismissed")
        mon_cmd(mon, "sendkey ctrl-q")
        expect("desktop-sci: exited", timeout=10.0)
        expect("space> ", timeout=10.0)
        serial.sendall(b"cat notes.txt\n")
        expect("two words", timeout=10.0)
        expect("space> ", timeout=10.0)
        serial.sendall(b"runapp wc notes.txt\n")
        expect("wc: notes.txt lines=5 words=15 bytes=82 longest-line-bytes=31", timeout=10.0)
        expect("runapp: app-wc returned 0x0000000000000000", timeout=10.0)
        expect("space> ", timeout=10.0)
        console.launch("gnome-apps", timeout=20)
        time.sleep(0.15)
        pointer = (960, 540)
        apps = shot("gnome-apps")
        # Compare the result of clicking 7 * 6 = with typing 42 and pressing Enter.
        for x, y in [(1007, 260), (1007, 331), (1271, 331), (1183, 399), (1271, 535)]:
            click(x, y, "focus=Calculator")
        # Wait for the history line, not a partially painted frame or the cleared display.
        calc = shot("gnome-apps-calc", lambda f: f.region(1190, 120, 116, 20) != apps.region(1190, 120, 116, 20)
                    and f.getpixel((980, 120)) == apps.getpixel((980, 120)))
        result = calc.region(1190, 180, 116, 36)
        if result == apps.region(1190, 180, 116, 36):
            raise AssertionError("keypad did not change result")
        send_and_wait_frame(b"c42\r", "focus=Calculator")
        shot("gnome-apps-42", lambda f: f.region(1190, 145, 116, 30) != calc.region(1190, 145, 116, 30)
             and f.region(1190, 180, 116, 36) == result)
        click(1550, 720, "focus=System Monitor")
        click(150, 680, "focus=Settings ws=0 placement=0 split=50")
        settings = shot("settings-50")
        if settings.region(300, 580, 600, 340) == apps.region(300, 580, 600, 340):
            raise AssertionError('settings did not replace apps')
        click(350, 656, "split=40")
        shot("settings-40")
        # Files opens a saved text snapshot without changing the editor buffer.
        click(642, 130, "focus=Reader ws=0 placement=0 read=89 scroll=0 ")
        shot("reader-readme")
        send_and_wait_frame(b"\x0fnotes.txt\r", "focus=Files ws=0 placement=0 selected=3")
        send_and_wait_frame(b"\x12", "focus=Reader ws=0 placement=0 read=82 scroll=0 ")
        shot("reader-notes")
        send_and_wait_frame(b"\x06", "read=82 scroll=0")
        down = key_frame("down", "read=82 scroll=1", "reader-scrolled")
        top = key_frame("up", "read=82 scroll=0", "reader-top")
        if not max(top.region(798, 906, 120, 20)) > 180 > max(down.region(798, 906, 120, 20)):
            raise AssertionError('scroll indicator did not move')
        send_and_wait_frame(b"\x06\x0fREADME.md\r", "focus=Files ws=0 placement=0 selected=1")
        text_file = shot("files-text")
        binary = key_frame("up", "selected=0", "files-binary")
        if binary.region(445, 96, 92, 24) == text_file.region(445, 96, 92, 24):
            raise AssertionError("Read still visible on binary")
        click(490, 108, "focus=Files ws=0 placement=0 selected=0")
        send_and_wait_frame(b"\r", "focus=Hex Inspector ws=0 placement=0 hex=0 bytes=40 ")
        shot("files-hex")
        send_and_wait_frame(b"\x0fbase converter\r", "focus=Base Converter ws=0 placement=0 base=10 value=0")
        send_and_wait_frame(b"165", "base=10 value=165 ")
        decimal = shot("base-decimal")
        click(745, 460, "base=16 value=165 ")
        send_and_wait_frame(b" ", "base=16 value=0 ")
        send_and_wait_frame(b"a5", "base=16 value=165 ")
        shot("base-hex", lambda f: f.region(885, 498, 230, 40) == decimal.region(885, 498, 230, 40))
        key_frame("down", "base=2 value=165 ", "base-binary")
        send_and_wait_frame(b"\x0821", "base=2 value=165 ")
        key_frame("up", "base=16 value=165 ", "base-return")
        send_and_wait_frame(b" ffffffff", "base=16 value=4294967295 ")
        maximum = shot("base-limit")
        send_and_wait_frame(b"1", "base=16 value=4294967295 ")
        shot("base-overflow", lambda f: f.region(950, 550, 170, 33) != maximum.region(950, 550, 170, 33))
        key_frame("spc", "base=16 value=0 ", "base-clear")
        send_and_wait_frame(b"\x0c", "cal=1")
        send_and_wait_frame(b"f\x1b", "base=16 value=0 ")
        click(960, 16, "cal=1")
        click(1210, 80, "focus=Calendar ws=0 placement=0 month=202312")
        december = shot("calendar-today")
        click(1200, 300, "month=202401")
        leap = key_frame("right", "month=202402", "calendar-leap")
        # Feb 29, 2024 is Thursday in week five. Friday must be blank.
        if not any(leap.getpixel((x, y))[0] > 100 for x in range(1018, 1050) for y in range(590, 615)):
            raise AssertionError('leap day missing')
        if not all(leap.getpixel((x, y))[0] < 100 for x in range(1093, 1125) for y in range(590, 615)):
            raise AssertionError('extra day after leap day')
        key_frame("left", "month=202401", "calendar-january")
        click(1140, 304, "month=202312")
        if shot("calendar-reset").region(700, 327, 520, 350) != december.region(700, 327, 520, 350):
            raise AssertionError('calendar did not reset to December')
        serial.sendall(b"\x11")
        expect("desktop-sci: exited", timeout=10.0)
        expect("space> ", timeout=10.0)

        console.launch("gnome-extra", timeout=20)
        time.sleep(0.15)
        pointer = (960, 540)
        extra = shot("gnome-extra")
        click(140, 192, "focus=Hex Inspector")
        if shot("gnome-extra-hex").region(240, 150, 640, 300) == extra.region(240, 150, 640, 300):
            raise AssertionError('hex view did not update')
        click(1050, 187, "focus=Tasks")
        send_and_wait_frame(b"one\rtwo\rthree\rfour\rfive\r", "focus=Tasks")
        populated = shot("tasks-populated")
        click(1050, 187, "focus=Tasks")
        toggled = shot("gnome-extra-tasks-toggle")
        if toggled.region(960, 175, 24, 24) == populated.region(960, 175, 24, 24):
            raise AssertionError('toggle did not change the populated row')
        send_and_wait_frame(b"ship-qa\r", "focus=Tasks")
        shot("gnome-extra-tasks-added", lambda f: f.region(990, 380, 180, 30) != toggled.region(990, 380, 180, 30))
        send_and_wait_frame(b"seven\reight\rnine\rten\r", "focus=Tasks")
        full = shot("tasks-full")
        previous = key_frame("up", "focus=Tasks", "tasks-previous")
        if previous.region(951, 373, 100, 2) == full.region(951, 373, 100, 2):
            raise AssertionError('previous page indicator did not change')
        send_and_wait_frame(b"\r", "focus=Tasks")
        click(1050, 201, "focus=Tasks")  # gap after the first visible row
        click(1050, 223, "focus=Tasks")  # seven rows fit; the fifth task is second
        key_frame("up", "focus=Tasks", "tasks-first-visible")
        key_frame("up", "focus=Tasks", "tasks-scroll-up")
        click(900, 780, "focus=Component Graph")
        graph = shot("gnome-extra-graph")
        if len({graph.getpixel((x, y)) for x in range(200, 1700, 8) for y in range(600, 1000, 8)}) < 8:
            raise AssertionError('graph lacks color variation')
        serial.sendall(b"\x11")
        expect("desktop-sci: exited", timeout=10.0)
        expect("space> ", timeout=10)
        serial.sendall(b"cat tasks.txt\n")
        reply = expect("space> ", timeout=10)
        if not ("[x] one\n" in reply.replace("\r", "") and "[ ] ship-qa" in reply):
            raise AssertionError('unexpected task completion states', reply)
        if "[ ] four" not in reply:
            raise AssertionError('fourth task missing', reply)
        if not ("[x] nine" in reply and "[ ] ten" in reply and "[x] five" in reply):
            raise AssertionError('unexpected task states after scrolling', reply)
        print("[7/7] Exercised all 13 apps and verified saved tasks through SpaciousFS")

        # Open Settings from a filtered bar. Reselecting the active desktop must
        # leave Settings visible, and switching away and back starts a fresh query.
        console.launch("alpenglowed")
        send_and_wait_frame(b"settings\r", "bar=0 q=8 focus=Settings")
        pointer = (960, 540)
        click(1060, 850, "bar=0 q=8 focus=Settings")
        shot("switch-desktop-shell", lambda f: f.getpixel((1380, 1028)) == accent)
        click(1260, 1028, "focus=Settings")
        shot("alpenglowed-floating", lambda f: f.getpixel((1206, 1028)) == accent and
             f.getpixel((1380, 1028)) != accent)
        click(1450, 1028, "focus=Settings")
        shot("alpenglowed-retiled", lambda f: f.getpixel((1206, 1028)) != accent and
             f.getpixel((1380, 1028)) == accent)
        for name, x, y, expected in [
            ("reselect", 1695, 890, "m=1 ov=0 qs=0 cal=0 bar=0 q=8 focus=Settings"),
            ("gnome", 1330, 890, "m=0 ov=0 qs=0 cal=0 bar=0 q=0 focus=Settings"),
            ("alpenglowed", 1695, 890, "m=1 ov=0 qs=0 cal=0 bar=1 q=0 focus=Settings selection=0"),
        ]:
            click(x, y, expected)
            switched = shot(f"switch-{name}")
            if name == "gnome":
                if switched.getpixel((500, 10)) != img_gnome.getpixel((500, 10)):
                    raise AssertionError('shell switch did not preserve top bar pixels')
        send_and_wait_frame(b"\x11", "desktop-sci: exited")
        expect("space> ", timeout=10)
        console.launch("orbit")
        pointer = (960, 540)
        click(180, 165, "focus=Terminal")
        send_and_wait_frame(b"fetch\rwc notes.txt\r", "focus=Terminal")
        shot("terminal-fetch")
        send_and_wait_frame(b"vro draft.txt\r", "modified=0 bytes=0")
        send_and_wait_frame(b"blue red blue", "modified=1 bytes=13")

        # Query edits don't change the document byte count. Wait for all four
        # highlighted cells above the glyphs, not an arbitrary frame of typing.
        def find_frame(name, start, width, reference=None, *, key=None):
            previous = None
            observed = []

            def settled(frame):
                nonlocal previous
                columns = [i for i in range(13) if frame.getpixel((984 + 10 * i, 135)) == (54, 85, 121)]
                carets = [i for i in range(14) if frame.getpixel((979 + 10 * i, 154)) == accent]
                row = frame.region(978, 132, 200, 26)
                state = (columns, carets, row == reference if reference is not None else None)
                if not observed or observed[-1] != state:
                    observed.append(state)
                # Scanout copies rows in order. Don't compare a wrapped match against
                # a partially painted reference, even if its first scanline is ready.
                stable = row == previous
                previous = row
                return (stable and columns == list(range(start, start + width)) and carets == [start]
                        and (reference is None or row == reference))

            try:
                # The guest writes a serial report synchronously after each repaint.
                # Consume it even when only the pixels distinguish successive hits.
                frame = (key_frame(key, "modified=1 bytes=13", name, settled) if key
                         else shot(name, settled))
                return frame.region(978, 132, 200, 26)
            except AssertionError as error:
                raise AssertionError(f"{error}; observed (highlights, carets, matches reference): {observed}") from error

        draft = find_frame("find-draft", 13, 0)
        key_frame("ctrl-f", "modified=1 bytes=13", "find-start")
        send_and_wait_frame(b"blue", "modified=1 bytes=13")
        first = find_frame("find-first", 0, 4)
        find_frame("find-next", 9, 4, key="right")
        find_frame("find-wrapped", 0, 4, first, key="right")
        find_frame("find-dismissed", 13, 0, draft, key="esc")
        send_and_wait_frame(b"\x13", "modified=0 bytes=13")
        send_and_wait_frame(b"\x11", "desktop-sci: exited")
        expect("space> ", timeout=10)
        reply = send_and_wait_frame(b"cat draft.txt\n", "space> ")
        if "blue red blue" not in reply.splitlines():
            raise AssertionError('unexpected edited text', reply)

        serial.close()
        mon.close()
        print(f"PASS: Orbit + Alpenglowed + 13 apps verified ({out_dir})")
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            proc.kill()
        for p in (serial_sock_path, mon_sock_path, out_dir / "frame.ppm"):
            if p.exists():
                p.unlink()


if __name__ == "__main__":
    args = parse_args()
    if not args.window_probe:
        check_shells(args, short_tiles=True)
    else:
        warm = check_shells(args, short_tiles=False, pressure=1)
        repeated = check_shells(args, short_tiles=False, pressure=5)
        if repeated != warm:
            raise AssertionError('resources changed after warmup', (warm, repeated))
        print('PASS five clean leases with full domains, refused sibling and stable resources')
    check_shells(args, short_tiles=False)
