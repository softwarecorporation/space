#!/usr/bin/env bash
set -euo pipefail
# Use the normal kernel, desktop, libraries and guest. Only the probe build
# attempts forbidden reads, sends an invalid commit or spins without returning.
build=${BUILD_DIR:?build-images.sh output required}
probe=$build/probe
mkdir -p "$probe/components/desktop" "$probe/components/text" "$probe/protocol"
renderer=()
if [[ -n ${INUIT_PAYLOAD:-} ]]; then
  python3 -B scripts/inuit_payload.py "$INUIT_PAYLOAD" "$probe/inuit.bin"
  cmp "$build/inuit.bin" "$probe/inuit.bin"
  renderer=("67:$probe/inuit.bin")
fi
cp components/text/text-{utf8,count,edit}.in "$probe/components/text/"
cp protocol/*.in "$probe/protocol/"
cp components/{ui-tokens,crepus-view,crepus-storage.generated}.in "$probe/components/"
cp components/desktop/{window-*,desktop-icons,desktop-radix,base-converter.generated,desktop-calendar,calendar-*.generated,task-row.generated,appearance-preset.generated,terminal-input}.in "$probe/components/desktop/"
cp components/desktop/{files-*,keycap,editor-status}.generated.in "$probe/components/desktop/"
sed '/^  let op = load64(mail)/a\
  if op == WINDOW-KEY && load64(mail + 8) == 33 { store64(WINDOW-STATE, load64(0x65000040)); return 0 }\
  if op == WINDOW-KEY && load64(mail + 8) == 35 { store64(mail + WINDOW-STATUS, FILES-DELETE); return 0 }\
  if op == WINDOW-KEY && load64(mail + 8) == 64 { store8(WINDOW-SNAPSHOT, 0); return 0 }
' components/desktop/window-files.in > "$probe/components/desktop/window-files.in"
# Every lease, including reopen after the forced fault, must start clean.
# The editor must retain work across DRAW and KEY entries in the same lease.
# The serial shell accepts ASCII only. Seed aébc inside the private draft.
sed '/^  let buf = EDITOR-DATA/a\
  let cache = view-cache()\
  if op == WINDOW-OPEN {\
    for word in 0..(WINDOW-VIEW-BYTES / 8) { if load64(cache + word * 8) != 0 { return -1 } }\
    store64(cache + WINDOW-VIEW-BYTES - 8, 731)\
  }\
  if op == WINDOW-KEY && arg == 37 {\
    if load64(cache + WINDOW-VIEW-BYTES - 8) != 731 || load64(cache + VIEW-LAYOUTS) == 0 { return -1 }\
    store64(buf, 0x6362A9C361); store64(state, 5)\
    store64(mail + WINDOW-STATUS, EDITOR-CHANGED); store64(mail + WINDOW-VALUE, 5); return 0\
  }\
  if op == WINDOW-KEY && arg == 33 { store64(state, load64(0x65000040)); return 0 }\
  if op == WINDOW-KEY && arg == 64 {\
    if load64(cache + VIEW-REUSES) == 0 { return -1 }\
    store64(mail + WINDOW-STATUS, EDITOR-SAVE); store64(mail + WINDOW-VALUE, load64(state)); return 0\
  }\
  if op == WINDOW-KEY && arg == 36 { store8(buf + 1, 0); return 0 }\
  if op == WINDOW-KEY && arg == 35 { store64(WINDOW-STATE + 2048, 1); return 0 }\
  if op == WINDOW-KEY && arg == 19 && load64(WINDOW-STATE + 2048) != 0 {\
    store64(mail + WINDOW-STATUS, EDITOR-SAVE); store64(mail + WINDOW-VALUE, NOTES-MAX); return 0\
  }
' components/desktop/window-editor.in > "$probe/components/desktop/window-editor.in"
# Lie about the operation and the split between filename and body, not the input.
sed '/^  let op = load64(mail)/a\
  if op == WINDOW-EVALUATE {\
    if desk-cstr-eq(mail + WINDOW-SIZE, "cat term.txt") != 0 {\
      store64(mail + WINDOW-STATUS, TERM-RM); return 0\
    }\
    if desk-cstr-eq(mail + WINDOW-SIZE, "write term.txt split") != 0 {\
      store64(mail + WINDOW-STATUS, TERM-WRITE); store64(mail + WINDOW-VALUE, 4); return 0\
    }\
  }
/^    let key = load64(mail + 8)/a\
    if key == 33 { store64(WINDOW-STATE, load64(0x67000040)); return 0 }\
    if key == 64 { store64(mail + WINDOW-STATUS, 80); return 0 }
' components/desktop/window-terminal.in > "$probe/components/desktop/window-terminal.in"
sed '/^  let arg = load64(mail + 8)/a\
  if op == WINDOW-KEY && arg == 33 { store64(TASK-TOP, load64(0x68000040)); return 0 }\
  if op == WINDOW-KEY && arg == 64 { store64(mail + WINDOW-STATUS, TASKS-APPEND); store64(mail + WINDOW-VALUE, 49); mem-fill64(mail + TASKS-ROWS, 0x4141414141414141, 7); return 0 }\
  if op == WINDOW-KEY && arg == 35 { store64(mail + WINDOW-STATUS, TASKS-APPEND); store64(mail + WINDOW-VALUE, 1); store8(mail + TASKS-ROWS, 10); return 0 }
' components/desktop/window-tasks.in > "$probe/components/desktop/window-tasks.in"
sed '/^  let arg = load64(mail + 8)/a\
  if op == WINDOW-KEY && arg == 33 { store64(SETTINGS-TAB, load64(0x68000040)); return 0 }\
  if op == WINDOW-KEY && (arg == 64 || arg == 35) {\
    store64(WINDOW-STATE + 512, arg)\
    store64(mail + WINDOW-STATUS, SETTINGS-SHELL)\
    store64(mail + WINDOW-VALUE, 1)\
    return 0\
  }
/^    let action = hit/a\
    let forged = load64(WINDOW-STATE + 512)\
    if forged != 0 {\
      store64(WINDOW-STATE + 512, 0)\
      store64(mail + WINDOW-STATUS, SETTINGS-SHELL)\
      store64(mail + WINDOW-VALUE, 1)\
      if forged == 35 { store64(mail + WINDOW-VALUE, 256 + (hit & 255)) }\
      return 0\
    }
' components/desktop/window-settings.in > "$probe/components/desktop/window-settings.in"
sed '/^  let op = load64(mail)/a\
  if op == WINDOW-KEY && load64(mail + 8) == 33 { store64(WINDOW-STATE, load64(0x6F000040)); return 0 }
' components/desktop/window-monitor.in > "$probe/components/desktop/window-monitor.in"
sed '/^  let op = load64(mail)/a\
  if op == WINDOW-KEY && load64(mail + 8) == 33 { store64(GRAPH-TOP, load64(0x6C000040)); return 0 }
' components/desktop/window-graph.in > "$probe/components/desktop/window-graph.in"
sed '/^  let key = load64(mail + 8)/a\
  if op == WINDOW-KEY && key == 33 { store64(CALENDAR-MONTH, load64(0x6F000040)); return 0 }
' components/desktop/window-calendar.in > "$probe/components/desktop/window-calendar.in"
sed '/^  let arg = load64(mail + 8)/a\
  if op == WINDOW-KEY && arg == 33 { store8(WINDOW-SNAPSHOT, 0); return 0 }\
  if op == WINDOW-KEY && arg == 64 { store64(READER-TOP, load64(0x6D000040)); return 0 }
' components/desktop/window-reader.in > "$probe/components/desktop/window-reader.in"
sed '/^  let arg = load64(mail + 8)/a\
  if op == WINDOW-KEY && arg == 33 { store8(WINDOW-SNAPSHOT, 0); return 0 }\
  if op == WINDOW-KEY && arg == 64 { store64(HEX-LEN, load64(0x6B000040)); return 0 }
' components/desktop/window-hex.in > "$probe/components/desktop/window-hex.in"
sed '/^  let arg = load64(mail + 8)/a\
  if op == WINDOW-KEY && arg == 33 { store64(SW-ACCUM, load64(0x6D000040)); return 0 }
' components/desktop/window-clocks.in > "$probe/components/desktop/window-clocks.in"
sed '/^fn radix-key(ch: Int)/a\
  if ch == 35 || ch == 37 { store64(WINDOW-STATE + 512, ch); return }\
  if ch == 33 { store64(RADIX-VALUE, load64(0x6D000040)); return }
/^  if op == WINDOW-DRAW { return window-commit/i\
  let failure = load64(WINDOW-STATE + 512)\
  if op == WINDOW-DRAW && failure != 0 {\
    desk-fill(0, 0, w, h, 0xFF00FF)\
    window-commit(w, h)\
    if failure == 37 { store64(RADIX-VALUE, load64(0x6D000040)) }\
    while failure == 35 { pause() }\
  }
' components/desktop/desktop-radix.in > "$probe/components/desktop/desktop-radix.in"
# Check disjoint stack pages on every activation, including the page above
# the initial stack pointer. A stale marker must fail the next entry.
sed '/^fn calculator-entry(mail: Int)/a\
  if load64(0x4F000000) != 0 || load64(0x4F037080) != 0 || load64(0x4F06FFF8) != 0 { return -1 }\
  store64(0x4F000000, 11)\
  store64(0x4F037080, 22)\
  store64(0x4F06FFF8, 33)
/^fn calc-key(ch: Int)/a\
  if ch == 33 { store64(RESULT, load64(0x100000)); return }\
  if ch == 64 { store64(WINDOW-STATE + 512, 1); return }\
  while ch == 35 { pause() }
/^  if op == WINDOW-PREVIEW ||/a\
    if load8(mail + 16) == 63 { store64(RESULT, load64(WINDOW-PIXELS)); return 0 }
/^    return window-commit/i\
    let draws = load64(WINDOW-STATE + 520) + 1\
    store64(WINDOW-STATE + 520, draws)\
    desk-fill(w - 8, 8, 2, 2, 0xAC0000 + draws)\
    if load64(WINDOW-STATE + 512) != 0 { window-commit(w + 1, h); return 0 }
' components/desktop/window-calc.in > "$probe/components/desktop/window-calc.in"
"${IN:?source-built compiler required}" compile --path "$probe/components/desktop/window-calc.in" \
  --entry calculator-entry --target native --target-triple x86_64-unknown-none \
  --emit sci --base 0x6D000000 --out "$probe/calc.sci"
python3 scripts/pack-spdp-sci.py --profile calculator "$probe/calc.sci" "$probe/calc.component-metadata.json" "$probe/calc.sci"
"$IN" compile --path "$probe/components/desktop/desktop-radix.in" \
  --entry radix-entry --target native --target-triple x86_64-unknown-none \
  --emit sci --base 0x6E000000 --out "$probe/radix.sci"
python3 scripts/pack-spdp-sci.py --profile radix "$probe/radix.sci" "$probe/radix.component-metadata.json" "$probe/radix.sci"
"$IN" compile --path "$probe/components/desktop/window-clocks.in" \
  --entry clocks-entry --target native --target-triple x86_64-unknown-none \
  --emit sci --base 0x6F000000 --out "$probe/clocks.sci"
python3 scripts/pack-spdp-sci.py --profile clocks "$probe/clocks.sci" "$probe/clocks.component-metadata.json" "$probe/clocks.sci"
"$IN" compile --path "$probe/components/desktop/window-calendar.in" \
  --entry calendar-entry --target native --target-triple x86_64-unknown-none \
  --emit sci --base 0x6C000000 --out "$probe/calendar.sci"
python3 scripts/pack-spdp-sci.py --profile calendar "$probe/calendar.sci" "$probe/calendar.component-metadata.json" "$probe/calendar.sci"
"$IN" compile --path "$probe/components/desktop/window-reader.in" \
  --entry reader-entry --target native --target-triple x86_64-unknown-none \
  --emit sci --base 0x6B000000 --out "$probe/reader.sci"
python3 scripts/pack-spdp-sci.py --profile reader "$probe/reader.sci" "$probe/reader.component-metadata.json" "$probe/reader.sci"
"$IN" compile --path "$probe/components/desktop/window-graph.in" \
  --entry graph-entry --target native --target-triple x86_64-unknown-none \
  --emit sci --base 0x6A000000 --out "$probe/graph.sci"
python3 scripts/pack-spdp-sci.py --profile graph "$probe/graph.sci" "$probe/graph.component-metadata.json" "$probe/graph.sci"
"$IN" compile --path "$probe/components/desktop/window-monitor.in" \
  --entry monitor-entry --target native --target-triple x86_64-unknown-none \
  --emit sci --base 0x68000000 --out "$probe/monitor.sci"
python3 scripts/pack-spdp-sci.py --profile monitor "$probe/monitor.sci" "$probe/monitor.component-metadata.json" "$probe/monitor.sci"
"$IN" compile --path "$probe/components/desktop/window-hex.in" \
  --entry hex-entry --target native --target-triple x86_64-unknown-none \
  --emit sci --base 0x69000000 --out "$probe/hex.sci"
python3 scripts/pack-spdp-sci.py --profile hex "$probe/hex.sci" "$probe/hex.component-metadata.json" "$probe/hex.sci"
"$IN" compile --path "$probe/components/desktop/window-tasks.in" \
  --entry tasks-entry --target native --target-triple x86_64-unknown-none \
  --emit sci --base 0x67000000 --out "$probe/tasks.sci"
python3 scripts/pack-spdp-sci.py --profile tasks "$probe/tasks.sci" "$probe/tasks.component-metadata.json" "$probe/tasks.sci"
"$IN" compile --path "$probe/components/desktop/window-terminal.in" \
  --entry terminal-entry --target native --target-triple x86_64-unknown-none \
  --emit sci --base 0x65000000 --out "$probe/terminal.sci"
python3 scripts/pack-spdp-sci.py --profile terminal "$probe/terminal.sci" "$probe/terminal.component-metadata.json" "$probe/terminal.sci"
"$IN" compile --path "$probe/components/desktop/window-settings.in" \
  --entry settings-entry --target native --target-triple x86_64-unknown-none \
  --emit sci --base 0x66000000 --out "$probe/settings.sci"
python3 scripts/pack-spdp-sci.py --profile settings "$probe/settings.sci" "$probe/settings.component-metadata.json" "$probe/settings.sci"
"$IN" compile --path "$probe/components/desktop/window-files.in" \
  --entry files-entry --target native --target-triple x86_64-unknown-none \
  --emit sci --base 0x64000000 --out "$probe/files.sci"
python3 scripts/pack-spdp-sci.py --profile files "$probe/files.sci" "$probe/files.component-metadata.json" "$probe/files.sci"
"$IN" compile --path "$probe/components/desktop/window-editor.in" \
  --entry editor-entry --target native --target-triple x86_64-unknown-none \
  --emit sci --base 0x63000000 --out "$probe/editor.sci"
python3 scripts/pack-spdp-sci.py --profile editor "$probe/editor.sci" "$probe/editor.component-metadata.json" "$probe/editor.sci"
python3 scripts/pack-sci-image.py "$build/kernel-standard.bin" "$probe/image.bin" \
  "7:$build/libspace.sci" "14:$build/appapi.sci" "49:$build/app-desktop.sci" "54:$probe/calc.sci" "55:$probe/radix.sci" \
  "56:$probe/clocks.sci" "57:$probe/calendar.sci" "58:$probe/reader.sci" "59:$probe/graph.sci" "60:$probe/hex.sci" "61:$probe/monitor.sci" \
  "62:$probe/tasks.sci" "63:$probe/settings.sci" "64:$probe/terminal.sci" "65:$probe/files.sci" "66:$probe/editor.sci" \
  ${renderer[@]+"${renderer[@]}"}
python3 scripts/check-desktop-shells.py --image "$probe/image.bin" --out-dir "$probe/screens" --window-probe

# A window client holds memory and display rights only. It gets no native
# syscall and no I/O privilege. Each copy of the image gives Calculator's entry
# a trampoline that saves the registers it touches, performs one act with the
# arguments a permitted caller would use, restores them and then runs the
# instructions it replaced. An act that was allowed would let Calculator open
# exactly as it does when the trampoline performs no act, so a refusal can come
# from the act alone. The control is the same image with nothing replaced.
python3 - "$probe/image.bin" "$probe/syscall" <<'PY'
from pathlib import Path
import re
import socket
import struct
import sys
import time

sys.path.insert(0, str(Path.cwd() / 'scripts'))
import gui_driver

ABORTED = b'window: CPL3 activation aborted'
FOCUSED = b' focus=Calculator '                # the focus field of a frame record
RETURN = re.compile(rb'  runapp: app-desktop returned 0x([0-9a-f]{16})\r?\n')   # the shell's whole return record
FAILURES = (b'CPL3 activation timed out', b'nanokernel fault', b'CPU EXCEPTION',
            b'desktop-sci: presentation failed')

image, out = Path(sys.argv[1]), Path(sys.argv[2])
original = image.read_bytes()
table_phys, = struct.unpack_from('<Q', original, 0xF00)
table = table_phys - 0x100000
magic, count = struct.unpack_from('<QQ', original, table)
records = [struct.unpack_from('<QQQQ', original, table + 16 + 32 * index) for index in range(count)]
index = next(index for index, record in enumerate(records) if record[0] == 54)
_, phys, size, _ = records[index]
base = phys - 0x100000                      # Calculator's 64-byte manifest, as an offset in the image file
entry, = struct.unpack_from('<Q', original, base + 16)   # its first instruction, as the client sees it
# calculator-entry starts with these two instructions. The trampoline ends by running them.
FIRST = bytes.fromhex('55 48 8d 2c 24')     # push rbp; lea rbp, [rsp]
assert original[base + 64:base + 64 + len(FIRST)] == FIRST, original[base + 64:base + 80].hex(' ')

def immediate(opcode, value):
    return bytes([opcode]) + struct.pack('<I', value)

# The trampoline saves every register the acts change, and the flags, then restores them.
SAVE = bytes.fromhex('50 51 52 56 57 41 53 9c')       # push rax, rcx, rdx, rsi, rdi, r11; pushfq
RESTORE = bytes.fromhex('9d 41 5b 5f 5e 5a 59 58')    # popfq; pop r11, rdi, rsi, rdx, rcx, rax
# sys_write takes the output stream, a buffer in the shared page and a length.
WRITE = immediate(0xb8, 0) + immediate(0xbf, 1) + immediate(0xbe, 0x70000000) + immediate(0xba, 1)
acts = {
    'scaffold': WRITE,                                   # the write arguments, and no act
    'int80-write': WRITE + bytes.fromhex('cd 80'),       # INT80: write
    'syscall-getpid': immediate(0xb8, 4) + bytes.fromhex('0f 05'),   # SYSCALL with a number other than the return
    'port-read': immediate(0xba, 0x3f8) + bytes.fromhex('ec'),      # in al, dx: a read of the serial port
}

def hooked(act):
    """Return the image with Calculator's entry made to run act before its own first instructions."""
    place = (size + 15) & -16                # after Calculator's image, inside the last page the loader maps
    trampoline = SAVE + act + RESTORE + FIRST
    grown = place + len(trampoline) + 5
    assert not any(original[base + size:base + grown]), 'bytes after Calculator are in use'
    assert grown <= ((size + 4095) & -4096), 'the trampoline does not fit in the last page'
    target = entry - 64 + place              # Calculator's base address plus its offset in the image
    patched = bytearray(original)
    # The entry jumps to the trampoline, which ends by jumping to the first instruction left in place.
    patched[base + 64:base + 64 + len(FIRST)] = b'\xe9' + struct.pack('<i', target - entry - 5)
    patched[base + place:base + grown] = trampoline + b'\xe9' + struct.pack('<i', entry + len(FIRST) - target - len(trampoline) - 5)
    struct.pack_into('<Q', patched, base + 24, grown)                      # the manifest's size
    struct.pack_into('<Q', patched, table + 16 + 32 * index + 16, grown)   # the boot table record's size
    return patched

def settle(driver):
    """Read the serial line until it has been silent for a moment."""
    quiet = time.monotonic() + 0.4
    while time.monotonic() < quiet:
        try:
            chunk = driver.serial.recv(65536)
        except socket.timeout:
            continue
        assert chunk, 'QEMU serial closed'
        driver.data.extend(chunk)
        quiet = time.monotonic() + 0.4

def draw_frame(driver):
    """Ask the desktop for one more frame and wait until it has drawn that one."""
    settle(driver)
    start = len(driver.data)
    driver.monitor.sendall(b'mouse_move 10 10\n')
    driver.wait(b'desktop-sci: frame done', start)

def leave(driver):
    """Leave the desktop and return the status in the shell's return record for the desktop."""
    start = len(driver.data)
    driver.serial.sendall(b'\x11')
    driver.wait(b'desktop-sci: exited', start)
    exited = driver.data.index(b'desktop-sci: exited', start)
    driver.wait(b'\n  runapp: ', exited)
    record = driver.data.index(b'\n  runapp: ', exited) + 1
    driver.wait(b'\n', record)
    match = RETURN.match(driver.data, record)
    assert match, bytes(driver.data[record:driver.data.index(b'\n', record) + 1])
    driver.wait(b'space> ', start)
    return match.group(1)

def finish(driver):
    """End the emulator while its serial line is still read, so nothing it printed is lost."""
    settle(driver)
    driver.monitor.sendall(b'quit\n')
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline:
        try:
            chunk = driver.serial.recv(65536)
        except socket.timeout:
            continue
        if not chunk:
            return
        driver.data.extend(chunk)
    raise TimeoutError('QEMU serial did not close within 10 seconds of quit')

for name, act in [('control', None), *acts.items()]:
    case = out / name
    case.mkdir(parents=True, exist_ok=True)
    (case / 'image.bin').write_bytes(original if act is None else hooked(act))
    refused = name in acts and name != 'scaffold'
    report = {'inputs': [], 'screenshots': []}
    with gui_driver.window_session(case, case / 'image.bin', report, None) as driver:
        driver.wait(b'space interactive shell')
        driver.serial.sendall(b'desktop orbit\n')
        driver.wait(b'desktop-sci: frame ready')
        launch = len(driver.data)
        driver.serial.sendall(b'\tcalc\r')
        if refused:
            driver.wait(ABORTED, launch)
        else:
            driver.wait(FOCUSED, launch)
        # A frame drawn after the launch shows that the desktop still runs.
        draw_frame(driver)
        status = leave(driver)
        finish(driver)
    # The session ends with the emulator, not with the first prompt read after the exit.
    session = bytes(driver.data)
    assert status == b'0000000000000000', (name, status)
    for failure in FAILURES:
        assert failure not in session, (name, failure)
    if refused:
        assert FOCUSED not in session, name
        print(f'PASS: {name}: refused with its activation aborted; the desktop then drew a frame and exited with status 0')
    else:
        assert ABORTED not in session, name
        if name == 'control':
            print('PASS: control: the unmodified Calculator opened and the desktop exited with status 0')
        else:
            print('PASS: scaffold: Calculator opened through the trampoline with no act, and the desktop exited with status 0')
PY
