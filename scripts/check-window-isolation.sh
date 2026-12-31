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
# syscall and no I/O privilege: INT80 and a SYSCALL other than the return end
# its activation, and a port read faults. Replace the first instructions of
# the Calculator probe in copies of the image and open Calculator once per
# copy. The control is the same image with nothing replaced.
python3 - "$probe/image.bin" "$probe/syscall" <<'PY'
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path.cwd() / 'scripts'))
import gui_driver

image, out = Path(sys.argv[1]), Path(sys.argv[2])
original = image.read_bytes()
table_phys, = struct.unpack_from('<Q', original, 0xF00)
table = table_phys - 0x100000
magic, count = struct.unpack_from('<QQ', original, table)
records = [struct.unpack_from('<QQQQ', original, table + 16 + 32 * index) for index in range(count)]
kind, phys, size, _ = next(record for record in records if record[0] == 54)
entry = phys - 0x100000 + 64
# mov eax,0; int 0x80 is write, whose serial right a window client lacks.
# mov eax,4; syscall is a syscall number other than the return.
# mov edx,0x3f8; in al,dx is a port read without I/O privilege.
probes = {
    'int80-write': 'b8 00000000 cd80',
    'syscall-getpid': 'b8 04000000 0f05',
    'port-read': 'ba f8030000 ec',
}
for name, code in [('control', None), *probes.items()]:
    patched = bytearray(original)
    if code:
        patch = bytes.fromhex(code)
        patched[entry:entry + len(patch)] = patch
    case = out / name
    case.mkdir(parents=True, exist_ok=True)
    (case / 'image.bin').write_bytes(patched)
    report = {'inputs': [], 'screenshots': []}
    with gui_driver.window_session(case, case / 'image.bin', report, None) as driver:
        driver.wait(b'space interactive shell')
        driver.serial.sendall(b'desktop orbit\n')
        driver.wait(b'desktop-sci: frame ready')
        start = len(driver.data)
        driver.serial.sendall(b'\tcalc\r')
        if code:
            driver.wait(b'window: CPL3 activation aborted', start)
            for other in (b'CPL3 activation timed out', b'nanokernel fault', b'CPU EXCEPTION'):
                if other in driver.data[start:]:
                    raise AssertionError(f'{name}: {other!r} instead of the aborted activation')
        else:
            driver.wait(b'focus=Calculator', start)
            if b'window: CPL3 activation' in driver.data[start:]:
                raise AssertionError('the unmodified Calculator probe was refused')
        # The desktop must still answer after the launch: leaving it ends the session.
        driver.wait(b'desktop-sci: frame done', start)
        driver.serial.sendall(b'\x11')
        driver.wait(b'desktop-sci: exited', start)
    print('PASS: ' + (f'{name}: the client was refused, its activation aborted and the desktop kept running'
                      if code else 'control: the unmodified Calculator opened'))
PY
