#!/usr/bin/env python3
"""End-to-end QEMU visual & interaction gate for Space's SCI v2 desktop shell
(GNOME Shell Smoked Glass, Alpenglowed mode, live switching, and expanded apps).
"""
import argparse
import os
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
    assert tokens[0] == b"P6", f"expected P6 PPM, got {tokens[0]!r}"
    w, h, maxv = int(tokens[1]), int(tokens[2]), int(tokens[3])
    assert maxv == 255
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


def parse_args():
    p = argparse.ArgumentParser()
    p.add_argument("--image", required=True, help="Path to packed standard.bin")
    p.add_argument("--out-dir", required=True, help="Directory for PNG screenshots")
    p.add_argument("--qemu", default="qemu-system-x86_64")
    return p.parse_args()


def wait_for(sock, buf, needle, timeout=30.0):
    deadline = time.time() + timeout
    while needle not in buf[0]:
        rem = deadline - time.time()
        if rem <= 0:
            raise RuntimeError(
                f"timed out waiting for {needle!r}; tail:\n{buf[0][-800:]}"
            )
        sock.settimeout(min(0.25, rem))
        try:
            chunk = sock.recv(4096)
            if not chunk:
                time.sleep(0.05)
                continue
            buf[0] += chunk.decode("latin1", errors="replace")
        except socket.timeout:
            pass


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
            break
        time.sleep(0.1)
    if not ppm_path.exists():
        raise RuntimeError(f"screendump did not produce {ppm_path}")
    w, h, rgb = load_ppm(ppm_path)
    save_png(png_path, w, h, rgb)
    return Frame(w, h, rgb)


def main():
    args = parse_args()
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
        "-rtc", "base=utc",
        "-vga", "std",
        "-display", "none",
        "-no-reboot",
        "-serial", f"unix:{serial_sock_path},server=on,wait=off",
        "-monitor", f"unix:{mon_sock_path},server=on,wait=off",
    ]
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

        buf = [""]
        wait_for(serial, buf, "space> ", timeout=35.0)
        print("[1/7] Booted standard.bin to shell")

        def send_and_wait_frame(payload: bytes, wait_text: str = "desktop-sci: frame done"):
            buf[0] = ""
            serial.sendall(payload)
            wait_for(serial, buf, wait_text, timeout=15.0)
            wait_for(serial, buf, "\n", timeout=5.0)

        def key_frame(key, marker, name):
            buf[0] = ""
            mon_cmd(mon, f"sendkey {key}")
            wait_for(serial, buf, marker, timeout=10)
            return capture(mon, out_dir / "frame.ppm", out_dir / f"{name}.png")

        # Launch GNOME Shell desktop
        buf[0] = ""
        serial.sendall(b"desktop gnome\n")
        wait_for(serial, buf, "desktop-sci: frame ready", timeout=25.0)
        time.sleep(0.15)
        img_gnome = capture(mon, out_dir / "frame.ppm", out_dir / "gnome-desktop.png")
        assert img_gnome.size == (1920, 1080), f"unexpected size {img_gnome.size}"
        assert img_gnome.getpixel((500, 10)) == (15, 15, 17), "smoked top bar missing"
        assert img_gnome.getpixel((1500, 10))[0] > img_gnome.getpixel((500, 10))[0], "opaque top bar"
        assert img_gnome.getpixel((500, 1))[0] > img_gnome.getpixel((500, 10))[0], "missing inner sheen"
        print("[2/7] Captured GNOME Smoked Glass desktop (1920x1080)")

        # GNOME Activities Overview (Ctrl+O)
        send_and_wait_frame(b"\x0f", "m=0 ov=1 qs=0 cal=0")
        img_ov = capture(mon, out_dir / "frame.ppm", out_dir / "gnome-overview.png")
        assert img_ov.getpixel((200, 100))[0] < 20 and img_ov.getpixel((200, 100)) != img_gnome.getpixel((200, 100)), "Overview backdrop mismatch"
        print("[3/7] Captured GNOME Activities Overview + Dash")

        # GNOME Show Apps (Ctrl+A)
        send_and_wait_frame(b"\x01", "m=0 ov=1 qs=0 cal=0")
        capture(mon, out_dir / "frame.ppm", out_dir / "gnome-appgrid.png")
        send_and_wait_frame(b"\x01", "m=0 ov=1 qs=0 cal=0")

        # Live inline math search inside GNOME Overview
        send_and_wait_frame(b"24*7+12", "m=0 ov=1 qs=0 cal=0 bar=1 q=7")
        capture(mon, out_dir / "frame.ppm", out_dir / "gnome-overview-search.png")
        # Clear overview via Escape
        send_and_wait_frame(b"\x1b", "m=0 ov=0 qs=0 cal=0")

        # GNOME Overview search: empty state, keyboard Down selection -> Text Editor,
        # live SparkFS save, pointer SparkFS file open, and Overview preview click-to-focus.
        send_and_wait_frame(b"\x0fzzzz", "ov=1 qs=0 cal=0 bar=1 q=4")
        capture(mon, out_dir / "frame.ppm", out_dir / "gnome-empty.png")
        send_and_wait_frame(b"\r\x08\x08\x08\x08te", "ov=1 qs=0 cal=0 bar=1 q=2")
        buf[0] = ""
        mon_cmd(mon, "sendkey down")
        wait_for(serial, buf, "ov=1 qs=0 cal=0 bar=1 q=2", timeout=5.0)
        selected = capture(mon, out_dir / "frame.ppm", out_dir / "gnome-selected.png")
        assert selected.getpixel((960, 212)) == (66, 66, 72), "second result not selected"
        send_and_wait_frame(b"\r", "ov=0 qs=0 cal=0 bar=1 q=0 focus=Text Editor")
        send_and_wait_frame(b"two words", "modified=1 bytes=191")
        capture(mon, out_dir / "frame.ppm", out_dir / "editor-modified.png")
        send_and_wait_frame(b"\x13", "modified=0 bytes=191")
        saved = capture(mon, out_dir / "frame.ppm", out_dir / "editor-saved.png")
        assert saved.getpixel((1045, 147)) == (68, 68, 73), "missing saved indicator"
        send_and_wait_frame(b"\x0fnotes.txt", "ov=1 qs=0 cal=0 bar=1 q=9")
        capture(mon, out_dir / "frame.ppm", out_dir / "gnome-file.png")
        mon_cmd(mon, "mouse_move 0 -380")
        buf[0] = ""
        mon_cmd(mon, "mouse_button 1")
        mon_cmd(mon, "mouse_button 0")
        wait_for(serial, buf, "ov=0 qs=0 cal=0 bar=1 q=0 focus=Files", timeout=6)
        capture(mon, out_dir / "frame.ppm", out_dir / "gnome-file-open.png")

        # Select Terminal by its Overview preview card, not the previously focused Files.
        send_and_wait_frame(b"\x0f", "ov=1 qs=0 cal=0 bar=1 q=0 focus=Files")
        mon_cmd(mon, "mouse_move -300 140")
        buf[0] = ""
        mon_cmd(mon, "mouse_button 1")
        mon_cmd(mon, "mouse_button 0")
        wait_for(serial, buf, "ov=0 qs=0 cal=0 bar=1 q=0 focus=Terminal", timeout=6)
        original = capture(mon, out_dir / "frame.ppm", out_dir / "gnome-preview-focus.png")
        header = original.getpixel((175, 108))
        for key, mode, left, right in [("left", 2, True, False), ("right", 3, False, True),
                                       ("up", 1, True, True), ("down", 0, False, False)]:
            frame = key_frame(f"meta_l-{key}", f"focus=Terminal ws=0 placement={mode}", f"gnome-{key}")
            assert (frame.getpixel((175, 44)) != original.getpixel((175, 44))) == left
            assert (frame.getpixel((1575, 44)) != original.getpixel((1575, 44))) == right
        assert frame.getpixel((175, 108)) == header, "floating header not restored"

        key_frame("meta_l", "ov=1", "gnome-super")
        mon_cmd(mon, "mouse_move 283 588")
        buf[0] = ""
        mon_cmd(mon, "mouse_button 1")
        mon_cmd(mon, "mouse_button 0")
        wait_for(serial, buf, "ws=1", timeout=10)
        empty = capture(mon, out_dir / "frame.ppm", out_dir / "gnome-workspace.png")
        assert empty.getpixel((938, 888)) == img_ov.getpixel((908, 888))
        assert empty.getpixel((908, 888)) != img_ov.getpixel((908, 888))
        key_frame("left", "focus=Terminal ws=0", "gnome-workspace-return")
        send_and_wait_frame(b"\x1b", "ov=0 qs=0 cal=0")

        # GNOME Quick Settings Popover (Ctrl+K)
        send_and_wait_frame(b"\x0b", "m=0 ov=0 qs=1 cal=0")
        img_qs = capture(mon, out_dir / "frame.ppm", out_dir / "gnome-quick-settings.png")
        assert img_qs.getpixel((1560, 56)) != img_gnome.getpixel((1560, 56)) and img_qs.getpixel((1560, 56))[0] > 40, "Quick Settings card mismatch"
        print("[4/7] Captured GNOME Quick Settings popover")

        # GNOME Calendar & Notifications Popover (Ctrl+L)
        send_and_wait_frame(b"\x0c", "m=0 ov=0 qs=0 cal=1")
        capture(mon, out_dir / "frame.ppm", out_dir / "gnome-calendar.png")
        print("[5/7] Captured GNOME Calendar & Notifications popover")

        # Only Settings can switch a running session. Neither legacy shortcut should.
        send_and_wait_frame(b"\x1b", "m=0 ov=0 qs=0 cal=0")
        mon_cmd(mon, "sendkey f6")
        send_and_wait_frame(b"\x07\x0fsettings\r", "m=0 ov=0 qs=0 cal=0 bar=1 q=0 focus=Settings")
        capture(mon, out_dir / "frame.ppm", out_dir / "gnome-settings.png")
        mon_cmd(mon, "mouse_move 107 -488")
        buf[0] = ""
        mon_cmd(mon, "mouse_button 1")
        mon_cmd(mon, "mouse_button 0")
        wait_for(serial, buf, "desktop-sci: switched mode=alpenglowed", timeout=10.0)
        wait_for(serial, buf, "m=1 ov=0 qs=0 cal=0 bar=1", timeout=15.0)
        time.sleep(0.15)
        img_alp = capture(mon, out_dir / "frame.ppm", out_dir / "alpenglowed-bar.png")
        assert img_alp.getpixel((960, 500)) != img_gnome.getpixel((960, 500)), "Alpenglowed did not repaint"
        print("[6/7] Switched live to Alpenglowed & captured Command Bar")

        # Alpenglowed command bar scrolling past 8 visible rows + empty state
        key_frame("up", "selection=12 ws=0", "alpenglowed-last")
        key_frame("down", "selection=0 ws=0", "alpenglowed-first")
        for index in range(1, 9):
            buf[0] = ""
            mon_cmd(mon, "sendkey down")
            wait_for(serial, buf, f"selection={index}", timeout=5)
        scrolled = capture(mon, out_dir / "frame.ppm", out_dir / "alpenglowed-scroll.png")
        assert scrolled.getpixel((596, 644)) == (228, 228, 231), "off-screen selection"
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
        tiled = capture(mon, out_dir / "frame.ppm", out_dir / "alpenglowed-tiled.png")
        wide = key_frame("meta_l-right", "split=60", "alpenglowed-wide")
        assert wide.getpixel((1050, 250)) == tiled.getpixel((750, 250)) != tiled.getpixel((1050, 250))
        key_frame("meta_l-left", "split=50", "alpenglowed-balanced")
        narrow = key_frame("meta_l-left", "split=40", "alpenglowed-narrow")
        assert narrow.getpixel((850, 250)) != tiled.getpixel((850, 250))

        # Exit desktop (Ctrl+Q), verify SparkFS round-trip via runapp wc, then launch showcases
        serial.sendall(b"\x11")
        wait_for(serial, buf, "desktop-sci: exited", timeout=10.0)
        wait_for(serial, buf, "space> ", timeout=10.0)
        buf[0] = ""
        serial.sendall(b"runapp wc notes.txt\n")
        wait_for(serial, buf, "wc: notes.txt lines=5 words=34 bytes=191 longest-line-bytes=51", timeout=10.0)
        wait_for(serial, buf, "runapp: app-wc returned 0x0000000000000000", timeout=10.0)
        wait_for(serial, buf, "space> ", timeout=10.0)
        buf[0] = ""
        serial.sendall(b"desktop gnome-apps\n")
        wait_for(serial, buf, "desktop-sci: frame ready", timeout=20.0)
        time.sleep(0.15)
        capture(mon, out_dir / "frame.ppm", out_dir / "gnome-apps.png")
        for dx, dy, split in [(-810, 140, 50), (200, -24, 40)]:
            mon_cmd(mon, f"mouse_move {dx} {dy}")
            buf[0] = ""
            mon_cmd(mon, "mouse_button 1")
            mon_cmd(mon, "mouse_button 0")
            wait_for(serial, buf, f"split={split}", timeout=10)
            capture(mon, out_dir / "frame.ppm", out_dir / f"settings-{split}.png")
        # Files opens a saved text snapshot without changing the editor buffer.
        mon_cmd(mon, "mouse_move 400 -526")
        buf[0] = ""
        mon_cmd(mon, "mouse_button 1")
        mon_cmd(mon, "mouse_button 0")
        wait_for(serial, buf, "focus=Reader ws=0 placement=0 read=93", timeout=10)
        capture(mon, out_dir / "frame.ppm", out_dir / "reader-readme.png")
        send_and_wait_frame(b"\x0fnotes.txt\r", "focus=Files ws=0 placement=0 selected=3")
        send_and_wait_frame(b"\r", "focus=Reader ws=0 placement=0 read=191")
        capture(mon, out_dir / "frame.ppm", out_dir / "reader-notes.png")
        send_and_wait_frame(b"\x06", "read=191 scroll=0")
        key_frame("down", "read=191 scroll=1", "reader-scrolled")
        key_frame("up", "read=191 scroll=0", "reader-top")
        send_and_wait_frame(b"\x06\x0fREADME.md\r", "focus=Files ws=0 placement=0 selected=1")
        key_frame("up", "selected=0", "files-binary")
        send_and_wait_frame(b"\r", "focus=Hex Inspector")
        capture(mon, out_dir / "frame.ppm", out_dir / "files-hex.png")
        serial.sendall(b"\x11")
        wait_for(serial, buf, "desktop-sci: exited", timeout=10.0)
        wait_for(serial, buf, "space> ", timeout=10.0)

        buf[0] = ""
        serial.sendall(b"desktop gnome-extra\n")
        wait_for(serial, buf, "desktop-sci: frame ready", timeout=20.0)
        time.sleep(0.15)
        capture(mon, out_dir / "frame.ppm", out_dir / "gnome-extra.png")
        serial.sendall(b"\x11")
        wait_for(serial, buf, "desktop-sci: exited", timeout=10.0)
        print("[7/7] Captured GNOME apps and opened SparkFS text and binary files")

        # Open Settings from a filtered bar. Reselecting the active desktop must
        # leave Settings visible, and switching away and back starts a fresh query.
        wait_for(serial, buf, "space> ", timeout=10)
        send_and_wait_frame(b"desktop alpenglowed\n", "desktop-sci: frame ready")
        send_and_wait_frame(b"settings\r", "bar=0 q=8 focus=Settings")
        for name, dx, dy, expected in [
            ("desktop-shell", 100, 310, "bar=0 q=8 focus=Settings"),
            ("reselect", 635, 40, "m=1 ov=0 qs=0 cal=0 bar=0 q=8 focus=Settings"),
            ("gnome", -365, 0, "m=0 ov=0 qs=0 cal=0 bar=0 q=0 focus=Settings"),
            ("alpenglowed", 365, 0, "m=1 ov=0 qs=0 cal=0 bar=1 q=0 focus=Settings selection=0"),
        ]:
            buf[0] = ""
            mon_cmd(mon, f"mouse_move {dx} {dy}")
            wait_for(serial, buf, "desktop-sci: frame done", timeout=10)
            buf[0] = ""
            mon_cmd(mon, "mouse_button 1")
            wait_for(serial, buf, expected, timeout=10)
            mon_cmd(mon, "mouse_button 0")
            capture(mon, out_dir / "frame.ppm", out_dir / f"switch-{name}.png")
        send_and_wait_frame(b"\x11", "desktop-sci: exited")

        serial.close()
        mon.close()
        print(f"PASS: GNOME + Alpenglowed + 11 apps verified ({out_dir})")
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
    main()
