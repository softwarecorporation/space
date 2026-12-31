#!/usr/bin/env python3
"""JIT and QEMU verification for Space's shared headless interaction helpers
(components/desktop/window-interaction.in), desktop-wm.in drag/focus rules,
and window client controls across Orbit and Alpenglowed.
"""
import argparse
import importlib.util
import json
import pathlib
import socket
import subprocess
import time


def load_shell_helpers():
    script = pathlib.Path(__file__).resolve().parent / "check-desktop-shells.py"
    spec = importlib.util.spec_from_file_location("check_desktop_shells", script)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def strip_package_and_imports(text: str) -> str:
    return "\n".join(
        line
        for line in text.splitlines()
        if not line.strip().startswith(("package ", "import "))
    )


def run_jit(compiler: str, src_path: pathlib.Path, out_base: pathlib.Path, expected: int):
    for profile in ("default", "lean", "harden"):
        run = subprocess.run(
            [
                compiler,
                "compile",
                "--path",
                str(src_path),
                "--target",
                "jit",
                "--profile",
                profile,
                "--out",
                str(out_base),
                "--json",
            ],
            capture_output=True,
            text=True,
            timeout=30,
        )
        if run.returncode != 0:
            raise AssertionError(
                f"JIT compile failed ({profile}) for {src_path.name}:\n{run.stdout}\n{run.stderr}"
            )
        report = json.loads(run.stdout)
        if not report.get("success") or report.get("eval_result") != {"Int": expected}:
            raise AssertionError(
                f"JIT assertion failed ({profile}) for {src_path.name}: expected {expected}, got {report}"
            )


def run_qemu_checks(image: pathlib.Path, out_dir: pathlib.Path, qemu: str):
    shells = load_shell_helpers()
    out_dir.mkdir(parents=True, exist_ok=True)
    serial_sock_path = out_dir / "serial.sock"
    mon_sock_path = out_dir / "mon.sock"
    irq_trace = out_dir / "pic.trace"
    ppm_path = out_dir / "frame.ppm"
    png_path = out_dir / "frame.png"
    for p in (serial_sock_path, mon_sock_path, ppm_path, png_path):
        if p.exists():
            p.unlink()

    cmd = [
        qemu,
        "-kernel", str(image),
        "-m", "512M",
        "-rtc", "base=2023-12-15T12:00:00",
        "-vga", "std",
        "-display", "none",
        "-no-reboot",
        "-trace", "enable=pic_interrupt", "-D", str(irq_trace),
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

        console = shells.DesktopConsole(serial)
        console.expect("space> ", timeout=35.0)
        boot_trace_size = irq_trace.stat().st_size
        pointer = [960, 540]

        def send_wait(payload: bytes, marker: str = "desktop-sci: frame done"):
            serial.sendall(payload)
            if marker == "space> ":
                return console.expect(marker, timeout=15.0)
            return console.expect_line(marker, timeout=15.0)

        def key_wait(key: str, marker: str):
            shells.mon_cmd(mon, f"sendkey {key}")
            return console.expect_line(marker, timeout=10.0)

        def mouse(command: str, marker: str = "desktop-sci: frame done"):
            shells.mon_cmd(mon, command)
            return console.expect_line(marker, timeout=10.0)

        def move(x: int, y: int):
            while (pointer[0], pointer[1]) != (x, y):
                dx = max(-400, min(400, x - pointer[0]))
                dy = max(-400, min(400, y - pointer[1]))
                mouse(f"mouse_move {dx} {dy}")
                pointer[0] += dx
                pointer[1] += dy

        def snap():
            return shells.capture(mon, ppm_path, png_path)

        def shot_until(pred, name: str):
            deadline = time.monotonic() + 10.0
            while True:
                f = snap()
                if pred(f):
                    return f
                if time.monotonic() >= deadline:
                    raise AssertionError(f"condition never met for {name}")

        # Seed predictable files before desktop launch.
        # Boot creates test.sci first; create README before the other fixtures
        # so its directory-order row is 1 in both shells, with distinct bytes.
        readme = b"Space interaction fixture"
        for name, data in ((b"README.md", readme), (b"alpha.txt", b"hello"), (b"zebra.txt", b"world")):
            out = send_wait(b"write " + name + b" " + data + b"\n", "space> ")
            if "written" not in out:
                raise AssertionError('write not confirmed', out)
        editor_marker = f"focus=Text Editor ws=0 placement=0 modified=0 bytes={len(readme)} "

        # --- 1. ORBIT DESKTOP ---
        console.launch("orbit")
        pointer[0], pointer[1] = 960, 540

        # Focus Files via Overview search, test Home/End roving selection.
        send_wait(b"\x0fREADME.md\r", "focus=Files")
        key_wait("home", "focus=Files ws=0 placement=0 selected=0")
        key_wait("end", "focus=Files ws=0 placement=0 selected=3")
        key_wait("home", "focus=Files ws=0 placement=0 selected=0")

        # Single-select README.md (row 1 at x=500, y=585), then double-click
        # within the 500 ms window activates Text Editor.
        move(500, 585)
        # Avoid mon_cmd's per-command delay between the two presses.
        mon.sendall(b"mouse_button 1\n")
        console.expect_line("focus=Files ws=0 placement=0 selected=1", timeout=10.0)
        mon.sendall(b"mouse_button 0\n")
        console.expect_line("desktop-sci: frame done", timeout=10.0)
        mon.sendall(b"mouse_button 1\n")
        console.expect_line(editor_marker, timeout=10.0)
        mouse("mouse_button 0")

        # Editor Find + Escape dismissal restores clean editor state.
        key_wait("ctrl-f", "focus=Text Editor")
        send_wait(b"Space", "focus=Text Editor")
        key_wait("esc", "focus=Text Editor")

        # Clocks keyboard parity: Space starts, Space pauses, Escape does NOT reset, r resets.
        send_wait(b"\x0fclocks\r", "focus=Clocks")
        ro_box = (820, 480, 220, 120)
        idle_ro = snap().region(*ro_box)
        key_wait("spc", "focus=Clocks")
        shot_until(lambda f: f.region(*ro_box) != idle_ro, "orbit-clocks-spc-run")
        key_wait("spc", "focus=Clocks")
        paused_ro = snap().region(*ro_box)
        if paused_ro == idle_ro:
            raise AssertionError('paused and idle frames are identical')
        shells.mon_cmd(mon, "sendkey esc")
        if snap().region(*ro_box) != paused_ro:
            raise AssertionError("Escape reset stopwatch")
        send_wait(b"r", "focus=Clocks")
        reset = shot_until(lambda f: f.region(*ro_box) == idle_ro, "orbit-clocks-r-reset")

        # Window dragging on Clocks titlebar.
        buttons = reset.region(880, 580, 220, 40)
        move(850, 260)
        mouse("mouse_button 1", "focus=Clocks")
        move(930, 320)
        shot_until(lambda f: f.region(960, 640, 220, 40) == buttons, "orbit-clocks-drag-preview")
        mouse("mouse_button 0")
        shot_until(lambda f: f.region(960, 640, 220, 40) == buttons, "orbit-clocks-dragged")

        # Base Converter Home/End roving navigation.
        send_wait(b"\x0fbase converter\r", "focus=Base Converter ws=0 placement=0 base=10 value=0")
        key_wait("end", "base=2 value=0")
        key_wait("home", "base=10 value=0")

        # Calendar Right + Space (Today parity).
        send_wait(b"\x0fcalendar\r", "focus=Calendar ws=0 placement=0 month=202312")
        key_wait("right", "month=202401")
        key_wait("spc", "month=202312")

        # Calculator gap-click rejection: clicking the gap between buttons leaves display unchanged.
        send_wait(b"\x0fcalculator\r", "focus=Calculator")
        send_wait(b"c12\r", "focus=Calculator")
        calc_before = snap().region(1400, 495, 360, 120)
        move(1494, 650)
        mouse("mouse_button 1", "focus=Calculator")
        mouse("mouse_button 0")
        if snap().region(1400, 495, 360, 120) != calc_before:
            raise AssertionError("gap click altered Calculator")

        # Overview Escape dismissal.
        send_wait(b"\x0f", "ov=1")
        key_wait("esc", "ov=0")
        send_wait(b"\x11", "desktop-sci: exited")
        console.expect("space> ", timeout=10.0)
        session = irq_trace.read_bytes()[boot_trace_size:]
        if b"pic_interrupt irq 1 intno 33" not in session:
            raise AssertionError("no PS/2 keyboard IRQ")
        if b"pic_interrupt irq 12 intno 44" not in session:
            raise AssertionError("no PS/2 mouse IRQ")
        print("PASS: Orbit QEMU interaction checks (Home/End, double-click, Clocks/Calendar/Radix parity, Calc gap-reject, drag, Escape)")

        # --- 2. ALPENGLOWED DESKTOP ---
        console.launch("alpenglowed")
        pointer[0], pointer[1] = 960, 540

        # Command bar Escape dismissal, then reopen via Tab.
        key_wait("esc", "bar=0")
        key_wait("tab", "bar=1")

        # Files Home/End roving selection and Enter edit activation.
        send_wait(b"/README.md\r", "focus=Files")
        key_wait("home", "focus=Files ws=0 placement=0 selected=0")
        key_wait("end", "focus=Files ws=0 placement=0 selected=3")
        key_wait("home", "focus=Files ws=0 placement=0 selected=0")
        key_wait("down", "focus=Files ws=0 placement=0 selected=1")
        send_wait(b"\r", editor_marker)

        # Clocks Enter keyboard parity + r reset in tiled layout.
        send_wait(b"\t" + b"\x08" * 16 + b"clocks\r", "focus=Clocks")
        # In the fourth tile, compare only the stopwatch digits after Start appears.
        alp_box = (1575, 915, 175, 40)
        idle = shot_until(lambda f: f.getpixel((1555, 1000)) == (132, 197, 255), "alpenglowed-clocks-start")
        alp_idle = idle.region(*alp_box)
        key_wait("ret", "focus=Clocks")
        shot_until(lambda f: f.region(*alp_box) != alp_idle, "alpenglowed-clocks-ret-run")
        key_wait("ret", "focus=Clocks")
        send_wait(b"r", "focus=Clocks")
        shot_until(lambda f: f.region(*alp_box) == alp_idle, "alpenglowed-clocks-r-reset")

        # Tasks Home/End roving selection + Enter toggle, and Escape keeps draft intact.
        send_wait(b"\t" + b"\x08" * 16 + b"tasks\r", "focus=Tasks")
        send_wait(b"one\rtwo\r", "focus=Tasks")
        send_wait(b"three", "focus=Tasks")
        shells.mon_cmd(mon, "sendkey esc")
        send_wait(b"\r", "focus=Tasks")
        key_wait("home", "focus=Tasks")
        key_wait("end", "focus=Tasks")
        send_wait(b"\r", "focus=Tasks")

        send_wait(b"\x11", "desktop-sci: exited")
        console.expect("space> ", timeout=10.0)
        out = send_wait(b"cat tasks.txt\n", "space> ")
        clean = out.replace("\r", "")
        if not ("[ ] one\n" in clean and "[ ] two\n" in clean and "[x] three\n" in clean):
            raise AssertionError('unexpected task list', clean)
        print("PASS: Alpenglowed QEMU interaction checks (Escape bar, Files Home/End+Enter, Clocks Enter/r parity, Tasks draft+Home/End+toggle)")

        serial.close()
        mon.close()
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            proc.kill()
        for p in (serial_sock_path, mon_sock_path, ppm_path, png_path):
            if p.exists():
                p.unlink()


def check_virtio_keyboard(image, out, qemu):
    shells = load_shell_helpers()
    path = out / 'keyboard.sock'
    path.unlink(missing_ok=True)
    cmd = [qemu, '-kernel', str(image), '-m', '512M', '-display', 'none', '-no-reboot',
           '-vga', 'none', '-device', 'virtio-gpu-pci', '-device', 'virtio-tablet-pci',
           '-device', 'virtio-keyboard-pci', '-qmp', 'stdio',
           '-serial', f'unix:{path},server=on,wait=on']
    with subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE) as proc, \
            socket.socket(socket.AF_UNIX) as serial:
        try:
            deadline = time.monotonic() + 10
            while not path.exists():
                if not (proc.poll() is None and time.monotonic() < deadline):
                    raise AssertionError('QEMU exited or timed out before its greeting')
                time.sleep(.05)
            serial.connect(str(path))
            if 'QMP' not in json.loads(proc.stdout.readline()):
                raise AssertionError('missing QMP greeting')
            console = shells.DesktopConsole(serial)

            def command(name, **args):
                proc.stdin.write(json.dumps(dict(execute=name, arguments=args)).encode() + b'\n')
                proc.stdin.flush()
                while True:
                    reply = json.loads(proc.stdout.readline())
                    if 'event' not in reply:
                        if 'return' not in reply:
                            raise AssertionError('QMP command failed', reply)
                        return

            def batch(events, marker):
                command('input-send-event', events=[dict(type='key', data=dict(
                    down=down, key=dict(type='qcode', data=key))) for key, down in events])
                console.expect_line(marker, timeout=10)

            command('qmp_capabilities')
            console.expect('space> ')
            for mode in ('gnome-overview', 'alpenglowed'):
                serial.sendall(f'desktop {mode}\n'.encode())
                log = console.expect_line('desktop-sci: frame ready')
                if 'virtio keyboard ready' not in log:
                    raise AssertionError('virtio keyboard not ready', log)
                # Release Ctrl at event 17. A stuck Ctrl turns the final q into Quit.
                packet = [('ctrl', True)] + [(k, d) for k in '1234567' for d in (True, False)]
                packet += [('8', True), ('ctrl', False), ('8', False), ('q', True), ('q', False)]
                # Cross the 64-slot ring without overflowing Orbit's 44-character field.
                for n in range(1, 5):
                    batch(packet, f' q={9*n} ')
                batch([('ctrl_r', True), ('q', True), ('q', False), ('ctrl_r', False)], 'desktop-sci: exited')
                console.expect('space> ', timeout=10)
            print('PASS: VirtIO keyboard burst, wrap, right Ctrl, exit and reopen with VirtIO GPU')
        finally:
            proc.terminate()
            path.unlink(missing_ok=True)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--in", dest="compiler", required=True, help="Source-built Inauguration binary")
    p.add_argument("--build-dir", default="/tmp/space-desktop-interaction")
    p.add_argument("--image", help="Optional packed standard.bin to run QEMU Orbit + Alpenglowed interaction checks")
    p.add_argument("--qemu", default="qemu-system-x86_64")
    args = p.parse_args()

    root = pathlib.Path(__file__).resolve().parents[1]
    out = pathlib.Path(args.build_dir).resolve()
    out.mkdir(parents=True, exist_ok=True)

    # Hold back the consumer through saturation. The pending release must
    # survive wraparound even if the controller sends no further IRQ edge.
    driver = (root / "components/devices/mouse.in").read_text()
    capture = driver[driver.index("const PS2-CAPACITY"):driver.index("fn ps2-seat-open(")]
    read = driver[driver.index("fn ps2-seat-next("):driver.index("fn ps2-seat-close(")]
    burst = out / "ps2-burst.in"
    burst.write_text("""
const PS2-STATUS = 100
const PS2-DATA = 96
var available: Int = 257
var consumed: Int = 0
var status-reads: Int = 0
var caller: Int = 7
var samples: [Int] = [""" + ",".join(["0"] * 256) + """]
fn store16(p: Int, v: Int) -> void { samples[p / 2] = v }
fn load16(p: Int) -> Int { return samples[p / 2] }
fn domain-get-current() -> Int { return caller }
fn irq-save() -> Int { return 0 }
fn irq-restore(flags: Int) -> void { return }
fn outb(port: Int, value: Int) -> void { return }
fn inb(port: Int) -> Int {
  if port == PS2-STATUS {
    status-reads += 1
    if consumed == available { return 0 }
    return 1 | ((consumed & 1) << 5)
  }
  consumed += 1
  if consumed == 257 { return 0xAA }
  return consumed & 255
}
""" + capture + read + """
fn main() -> Int {
  ps2-owner = 7
  ps2-interrupt(33)
  if consumed != 16 { return 1 }
  for i in 0..16 { ps2-interrupt(44) }
  if consumed != 256 { return 2 }
  caller = 8
  if ps2-seat-next() != -1 { return 3 }
  caller = 7
  for i in 0..256 {
    if (ps2-seat-next() & 0x20ff) != (((i + 1) & 255) | ((i & 1) << 13)) { return 4 }
  }
  if ps2-seat-next() != 0x01AA || ps2-seat-next() != -1 { return 5 }

  // A single IRQ exhausts the capture budget without filling the ring.
  ps2-head = 0
  ps2-tail = 0
  available = 17
  consumed = 0
  ps2-interrupt(33)
  if consumed != 16 { return 6 }
  for i in 0..17 {
    if ps2-seat-next() != ((0x0101 + i) | ((i & 1) << 13)) { return 7 }
  }
  if consumed != 17 || ps2-head != ps2-tail { return 8 }
  let idle-reads = status-reads
  if ps2-seat-next() != -1 || status-reads != idle-reads { return 9 }
  return 42
}
""")
    run_jit(args.compiler, burst, out / "ps2-burst", 42)

    interaction_src = strip_package_and_imports(
        (root / "components/desktop/window-interaction.in").read_text()
    )

    # 1. Shared interaction helpers used by desktop-wm.in and window clients
    suite = interaction_src + """
fn main() -> Int {
  if ui-clamp(5, 10, 20) != 10 { return 1 }
  if ui-clamp(25, 10, 20) != 20 { return 2 }
  if ui-clamp(15, 10, 20) != 15 { return 3 }
  if ui-clamp(5, 20, 10) != 20 { return 4 }

  if ui-key-is-activate(UI-KEY-ENTER, 0) != 1 { return 10 }
  if ui-key-is-activate(UI-KEY-CR, 0) != 1 { return 11 }
  if ui-key-is-activate(UI-KEY-SPACE, 0) != 0 { return 12 }
  if ui-key-is-activate(UI-KEY-SPACE, 1) != 1 { return 13 }

  if ui-roving-delta(UI-KEY-LEFT, UI-AXIS-HORIZONTAL) != -1 { return 20 }
  if ui-roving-delta(UI-KEY-RIGHT, UI-AXIS-HORIZONTAL) != 1 { return 21 }
  if ui-roving-delta(UI-KEY-UP, UI-AXIS-HORIZONTAL) != 0 { return 22 }
  if ui-roving-delta(UI-KEY-UP, UI-AXIS-BOTH) != -1 { return 23 }
  if ui-roving-delta(UI-KEY-RIGHT, UI-AXIS-BOTH) != 1 { return 24 }

  if ui-list-step(UI-KEY-UP, 0, 0, UI-WRAP-CLAMP) != -1 { return 30 }
  if ui-list-step(UI-KEY-UP, 0, 4, UI-WRAP-CLAMP) != 0 { return 31 }
  if ui-list-step(UI-KEY-UP, 0, 4, UI-WRAP-LOOP) != 3 { return 32 }
  if ui-list-step(UI-KEY-DOWN, 3, 4, UI-WRAP-CLAMP) != 3 { return 33 }
  if ui-list-step(UI-KEY-DOWN, 3, 4, UI-WRAP-LOOP) != 0 { return 34 }
  if ui-list-step(UI-KEY-HOME, 3, 4, UI-WRAP-LOOP) != 0 { return 35 }
  if ui-list-step(UI-KEY-END, 0, 4, UI-WRAP-LOOP) != 3 { return 36 }
  if ui-list-step(UI-KEY-LEFT, 1, 4, UI-WRAP-LOOP) != -1 { return 37 }
  if ui-list-step(UI-KEY-DOWN, -1, 5, UI-WRAP-CLAMP) != 0 { return 38 }
  if ui-list-step(UI-KEY-UP, -1, 5, UI-WRAP-CLAMP) != 4 { return 39 }

  if ui-viewport-follow(0, 3, 4, 10) != 0 { return 50 }
  if ui-viewport-follow(7, 2, 4, 10) != 4 { return 51 }
  if ui-viewport-follow(3, 2, 4, 10) != 2 { return 52 }
  if ui-viewport-follow(2, 5, 4, 3) != 0 { return 53 }

  if ui-rect-hit(10, 20, 100, 50, 10, 20) != 1 { return 60 }
  if ui-rect-hit(10, 20, 100, 50, 110, 20) != 0 { return 61 }
  if ui-circle-hit(100, 100, 18, 118, 100) != 1 { return 62 }
  if ui-circle-hit(100, 100, 18, 119, 100) != 0 { return 63 }

  if ui-list-hit(50, 68, 20, 68, 200, 42, 36, 4, 2, 10) != 2 { return 64 }
  if ui-list-hit(50, 105, 20, 68, 200, 42, 36, 4, 2, 10) != -1 { return 65 }
  if ui-list-hit(50, 110, 20, 68, 200, 42, 36, 4, 2, 10) != 3 { return 66 }
  if ui-list-hit(50, 110, 20, 68, 200, 42, 36, 4, 2, 3) != -1 { return 67 }

  if ui-hlist-hit(222, 90, 222, 80, 104, 96, 34, 3) != 0 { return 68 }
  if ui-hlist-hit(320, 90, 222, 80, 104, 96, 34, 3) != -1 { return 69 }
  if ui-hlist-hit(326, 90, 222, 80, 104, 96, 34, 3) != 1 { return 70 }

  if ui-grid-hit(16, 132, 16, 132, 4, 5, 80, 60, 8, 8) != 0 { return 71 }
  if ui-grid-hit(97, 132, 16, 132, 4, 5, 80, 60, 8, 8) != -1 { return 72 }
  if ui-grid-hit(104, 200, 16, 132, 4, 5, 80, 60, 8, 8) != 5 { return 73 }
  if ui-grid-hit(104, 195, 16, 132, 4, 5, 80, 60, 8, 8) != -1 { return 74 }

  return 42
}
"""
    suite_path = out / "interaction-primitives.in"
    suite_path.write_text(suite)
    run_jit(args.compiler, suite_path, out / "interaction-primitives", 42)
    print("PASS: window-interaction.in helpers verified across default, lean, harden profiles")

    # 2. desktop-wm.in focus authority and wm-drag-begin/move/commit/cancel lifecycle
    wm_src = strip_package_and_imports(
        (root / "components/desktop/desktop-wm.in").read_text()
    )
    wm_suite = """
const APP-TERMINAL = 0
const APP-FILES = 1
const APP-NOTES = 2
const APP-CALC = 3
const APP-SYSMON = 4
const APP-SETTINGS = 5
const APP-CLOCK = 6
const APP-HEX = 7
const APP-TASKS = 8
const APP-GRAPH = 9
const APP-RADIX = 10
const APP-CALENDAR = 11
const APP-READER = 12
const APP-COUNT = 13

const LAYOUT-FLOATING = 0
const LAYOUT-TILED = 1
const WINDOW-OPEN = 1
const WINDOW-CLOSE = 3
const WINDOW-FOCUS = 9
const WINDOW-BLUR = 10

var desk-layout-mode: Int = LAYOUT-FLOATING
var desk-fb-w: Int = 1920
var desk-fb-h: Int = 1080
var desk-dirty: Int = 0
var focus-state: [Int] = array-repeat(0, 16)

fn desk-topbar-h() -> Int { return 32 }
fn desk-cstr-ptr(s: Int) -> Int { return 0 }
fn desk-app-name(role: Int) -> Int { return 0 }
fn window-kind(role: Int) -> Int { return 1 }
fn window-event(role: Int, op: Int, arg: Int, text: Int) -> Int {
  if op == WINDOW-FOCUS { focus-state[role] = 1 }
  if op == WINDOW-BLUR { focus-state[role] = 0 }
  if op == WINDOW-CLOSE { focus-state[role] = -1 }
  return 0
}
""" + interaction_src + "\n" + wm_src + """
fn main() -> Int {
  wm-init()
  let a = wm-create(APP-TERMINAL, 0, 100, 100, 600, 400)
  let b = wm-create(APP-FILES, 0, 200, 200, 600, 400)
  if wm-focused != b { return 1 }
  if focus-state[APP-FILES] != 1 || focus-state[APP-TERMINAL] != 0 { return 2 }

  // Drag begin, topbar-clamped move, cancel restores pre-drag coordinates
  if wm-drag-begin(b, 250, 210) != 1 || wm-drag-win != b { return 3 }
  if wm-drag-move(350, 10) != 1 { return 4 }
  if windows[b].x != 300 || windows[b].y != 32 { return 5 }
  if wm-drag-cancel() != 1 || wm-drag-win != -1 { return 6 }
  if windows[b].x != 200 || windows[b].y != 200 { return 7 }

  // Drag commit preserves moved coordinates
  if wm-drag-begin(b, 250, 210) != 1 { return 8 }
  if wm-drag-move(330, 260) != 1 { return 9 }
  if wm-drag-commit() != 1 || wm-drag-win != -1 { return 10 }
  if windows[b].x != 280 || windows[b].y != 250 { return 11 }

  // Focusing another window cancels active drag and updates seat focus
  if wm-drag-begin(b, 300, 260) != 1 { return 12 }
  if wm-drag-move(400, 360) != 1 { return 13 }
  wm-focus(a)
  if wm-drag-win != -1 || windows[b].x != 280 || windows[b].y != 250 { return 14 }
  if focus-state[APP-TERMINAL] != 1 || focus-state[APP-FILES] != 0 { return 15 }

  // Minimizing active drag clears drag and shifts focus to visible sibling
  if wm-drag-begin(a, 120, 110) != 1 { return 16 }
  wm-minimize(a)
  if wm-drag-win != -1 || wm-focused != b { return 17 }
  if focus-state[APP-FILES] != 1 || focus-state[APP-TERMINAL] != 0 { return 18 }

  // Workspace switch cancels drag
  wm-focus(a)
  if wm-drag-begin(a, 120, 110) != 1 { return 19 }
  wm-switch-ws(1)
  if wm-drag-win != -1 || wm-focused != -1 { return 20 }
  wm-switch-ws(0)
  if wm-focused != a { return 21 }

  // Clamped column split
  wm-size-columns(90)
  if wm-left-percent != 60 { return 22 }
  wm-size-columns(10)
  if wm-left-percent != 40 { return 23 }
  wm-size-columns(50)
  if wm-left-percent != 50 { return 24 }

  // Snapping clears drag and blocks dragging maximized windows
  if wm-drag-begin(a, 120, 110) != 1 { return 25 }
  wm-place(a, WM-FULL)
  if wm-drag-win != -1 { return 26 }
  if wm-drag-begin(a, 120, 40) != 0 { return 27 }

  return 42
}
"""
    wm_path = out / "wm-interaction.in"
    wm_path.write_text(wm_suite)
    run_jit(args.compiler, wm_path, out / "wm-interaction", 42)
    print("PASS: desktop-wm.in focus and drag rules verified across default, lean, harden profiles")

    # 3. window-settings-controls.in & window-files-controls.in shared suites
    settings_src = strip_package_and_imports(
        (root / "components/desktop/window-settings-controls.in").read_text()
    )
    settings_suite = """
const UI-SKY = 1
const UI-LILAC = 2
const UI-MINT = 3
const UI-APRICOT = 4
const UI-ROSE = 5
const UI-INK = 6
const UI-TEXT = 7
fn desk-cstr-ptr(s: Int) -> Int { return 0 }
fn desk-accent() -> Int { return UI-SKY }
""" + interaction_src + "\n" + settings_src + """
fn main() -> Int {
  if settings-hit(0, 860, 520, -1, 50) != 0 { return 1 }
  if settings-hit(0, 860, 520, 860, 50) != 0 { return 2 }

  if settings-hit(1, 860, 520, 50, 20) != SETTINGS-PAGE + 0 { return 3 }
  if settings-hit(1, 860, 520, 50, 56) != 0 { return 4 }
  if settings-hit(1, 860, 520, 50, 62) != SETTINGS-PAGE + 1 { return 5 }
  if settings-hit(1, 860, 520, 50, 146) != SETTINGS-PAGE + 3 { return 6 }

  if settings-hit(0, 860, 520, 300, 70) != SETTINGS-PRESET + 0 { return 7 }
  if settings-hit(0, 860, 520, 300, 105) != 0 { return 8 }
  if settings-hit(0, 860, 520, 300, 160) != SETTINGS-PRESET + 2 { return 9 }
  if settings-hit(0, 860, 520, 222 + 18, 268) != SETTINGS-ACCENT + 0 { return 10 }
  if settings-hit(0, 860, 520, 222 + 18 + 4 * 46, 268) != SETTINGS-ACCENT + 4 { return 11 }
  if settings-hit(0, 860, 520, 222 + 18 + 20, 268) != 0 { return 12 }

  let w = 860
  let card = (w - 248 - 18) / 2
  if settings-hit(1, w, 520, 230, 120) != SETTINGS-SHELL + SHELL-GNOME { return 13 }
  if settings-hit(1, w, 520, 222 + card + 5, 120) != 0 { return 14 }
  if settings-hit(1, w, 520, 222 + card + 25, 120) != SETTINGS-SHELL + SHELL-ALPENGLOWED { return 15 }
  let ly = layout-button-top(520)
  if settings-hit(1, w, 520, 230, ly + 10) != SETTINGS-LAYOUT + LAYOUT-FLOATING { return 16 }
  if settings-hit(1, w, 520, 222 + 165, ly + 10) != 0 { return 17 }
  if settings-hit(1, w, 520, 222 + 180, ly + 10) != SETTINGS-LAYOUT + LAYOUT-TILED { return 18 }

  if settings-hit(2, w, 520, 230, 90) != SETTINGS-SPLIT + 40 { return 19 }
  if settings-hit(2, w, 520, 222 + 98, 90) != 0 { return 20 }
  if settings-hit(2, w, 520, 222 + 104 + 10, 90) != SETTINGS-SPLIT + 50 { return 21 }
  if settings-hit(2, w, 520, 222 + 208 + 10, 90) != SETTINGS-SPLIT + 60 { return 22 }

  return 42
}
"""
    settings_path = out / "settings-controls.in"
    settings_path.write_text(settings_suite)
    run_jit(args.compiler, settings_path, out / "settings-controls", 42)
    print("PASS: window-settings-controls.in verified across default, lean, harden profiles")

    files_src = strip_package_and_imports(
        (root / "components/desktop/window-files-controls.in").read_text()
    )
    files_suite = """
const WINDOW-KEY = 2
const WINDOW-CLICK = 8
const VIEW-FILES-OPEN = 1
const VIEW-FILES-EDIT = 2
var mail-bytes: [Int] = array-repeat(0, 128)
fn load8(p: Int) -> Int { return mail-bytes[p] }
fn load64(p: Int) -> Int {
  let v = 0
  let i = 7
  while i >= 0 {
    v = (v << 8) | (mail-bytes[p + i] & 255)
    i -= 1
  }
  return v
}
fn store8(p: Int, v: Int) -> void { mail-bytes[p] = v & 255; return }
fn store64(p: Int, v: Int) -> void {
  let i = 0
  while i < 8 {
    mail-bytes[p + i] = (v >> (i * 8)) & 255
    i += 1
  }
  return
}
fn files-visible-rows(ch: Int) -> Int {
  if ch < 107 { return 0 }
  return (ch - 67) / 40
}
fn files-first-row(rows: Int, selected: Int) -> Int {
  if rows > 0 && selected >= rows { return selected - rows + 1 }
  return 0
}
fn view-hit(ir: Int, x: Int, y: Int, w: Int, h: Int, mx: Int, my: Int, action: Int) -> Int {
  return ui-rect-hit(x, y, w, h, mx, my)
}
""" + interaction_src + "\n" + files_src + """
fn setup-key(key: Int, count: Int, sel: Int, editable: Int) -> void {
  store64(0, WINDOW-KEY)
  store64(8, key)
  store8(60, count)
  store8(61, sel)
  store8(62, editable)
  return
}
fn setup-click(x: Int, y: Int, w: Int, h: Int, count: Int, sel: Int, editable: Int) -> void {
  store64(0, WINDOW-CLICK)
  store64(8, (x << 32) | (y & 0xFFFFFFFF))
  store64(16, w)
  store64(24, h)
  store8(60, count)
  store8(61, sel)
  store8(62, editable)
  return
}
fn main() -> Int {
  setup-key(UI-KEY-DOWN, 0, 0, 1)
  if files-intent(0) != 0 { return 1 }
  setup-click(30, 500 - 70, 860, 500, 0, 0, 0)
  if files-intent(0) != FILES-NEW { return 2 }
  setup-click(30, 500 - 30, 860, 500, 0, 0, 0)
  if files-intent(0) != 0 { return 3 }

  setup-key(UI-KEY-UP, 4, 0, 1)
  if files-intent(0) != 0 { return 4 }
  setup-key(UI-KEY-DOWN, 4, 0, 1)
  if files-intent(0) != 2 { return 5 }
  setup-key(UI-KEY-END, 4, 0, 1)
  if files-intent(0) != 4 { return 6 }
  setup-key(UI-KEY-HOME, 4, 3, 1)
  if files-intent(0) != 1 { return 7 }
  setup-key(UI-KEY-HOME, 4, 0, 1)
  if files-intent(0) != 0 { return 8 }

  setup-key(UI-KEY-ENTER, 4, 1, 1)
  if files-intent(0) != FILES-EDIT { return 9 }
  setup-key(UI-KEY-ENTER, 4, 0, 0)
  if files-intent(0) != FILES-OPEN { return 10 }
  setup-key(5, 4, 0, 0)
  if files-intent(0) != 0 { return 11 }
  setup-key(5, 4, 1, 1)
  if files-intent(0) != FILES-EDIT { return 12 }
  setup-key(18, 4, 1, 1)
  if files-intent(0) != FILES-OPEN { return 13 }

  setup-click(200, 58 + 80 + 10, 860, 500, 4, 0, 1)
  if files-intent(0) != 3 { return 14 }
  setup-click(30, 500 - 30, 860, 500, 4, 1, 1)
  if files-intent(0) != FILES-DELETE { return 15 }

  return 42
}
"""
    files_path = out / "files-controls.in"
    files_path.write_text(files_suite)
    run_jit(args.compiler, files_path, out / "files-controls", 42)
    print("PASS: window-files-controls.in verified across default, lean, harden profiles")

    if args.image:
        run_qemu_checks(pathlib.Path(args.image), out / "qemu", args.qemu)
        check_virtio_keyboard(args.image, out, args.qemu)


if __name__ == "__main__":
    main()
