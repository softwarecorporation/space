#!/usr/bin/env bash
set -euo pipefail
trap '' PIPE

# check-image-variants.sh — Prove the Space 0.1.0 image variants:
#   1. standard.bin boots the full stack and registers kernel exports plus
#      libspace (7), appapi (14) and the Rust providers (74, 76, 79, 81 and 83).
#   2. minimal.bin boots the core-only nanokernel (smaller, no display /
#      network runtime components) with the same dynamic linker and shell.
#   3. The full preinstalled app set runs on demand from the shell in BOTH
#      images (runapp calc|notes|hd|sum|man|files|clock|sysinfo|sysmon|
#      bench), binding kernel exports, libspace, and appapi at load time.

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="${BUILD_DIR:-/tmp/space-variants-check}"
SERIAL_STD="$BUILD_DIR/standard.log"
SERIAL_MIN="$BUILD_DIR/minimal.log"

GUI_PROFILE="${GUI_PROFILE:-window}" BUILD_DIR="$BUILD_DIR" "$SCRIPT_DIR/build-images.sh" >/dev/null

# Static SCI v2 manifest & import-resolution gate across all packed modules.
# Catches missing runtime/compiler symbols (such as abort or malloc) or
# malformed SCI v2 tables before QEMU even boots.
python3 - "$BUILD_DIR" <<'PY'
import pathlib, struct, sys

build = pathlib.Path(sys.argv[1])
SCI_V2 = 0x5343490000000002
KERNEL_BASE = 0x100000
KERNEL_HEADER_OFF = 0x1000


def kernel_exports(path: pathlib.Path) -> set[str]:
    data = path.read_bytes()
    table_va = struct.unpack_from("<Q", data, KERNEL_HEADER_OFF + 40)[0]
    assert table_va > KERNEL_BASE, f"{path.name}: missing kernel export table"
    table_off = table_va - KERNEL_BASE
    count = struct.unpack_from("<Q", data, table_off)[0]
    assert count > 0, f"{path.name}: empty kernel export table"
    names = set()
    for i in range(count):
        name_rel, _code_rel = struct.unpack_from("<2Q", data, table_off + 8 + i * 16)
        start = table_off + name_rel
        end = data.index(b"\x00", start)
        names.add(data[start:end].decode("ascii"))
    return names


inspected = set()


def inspect_sci(path: pathlib.Path) -> tuple[set[str], set[str]]:
    inspected.add(path)
    data = path.read_bytes()
    assert len(data) >= 64, f"{path.name}: truncated SCI v2 header"
    magic, _flags, entry, size, exp_cnt, exp_off, imp_cnt, imp_off = struct.unpack_from("<8Q", data, 0)
    assert magic == SCI_V2, f"{path.name}: expected SCI v2 magic, got {magic:#x}"
    assert size == len(data), f"{path.name}: header size {size} != file size {len(data)}"
    assert (entry & 0xFFF) == 64, f"{path.name}: entry {entry:#x} not page-base + 64"
    exports = set()
    for i in range(exp_cnt):
        name_off, code_off = struct.unpack_from("<2Q", data, exp_off + i * 16)
        assert 64 <= name_off < size and code_off < size, f"{path.name}: bad export[{i}]"
        end = data.index(b"\x00", name_off)
        exports.add(data[name_off:end].decode("ascii"))
    imports = set()
    for i in range(imp_cnt):
        name_off, site = struct.unpack_from("<2Q", data, imp_off + i * 16)
        assert 64 <= name_off < size and site + 5 <= size - 64, f"{path.name}: bad import[{i}]"
        end = data.index(b"\x00", name_off)
        imports.add(data[name_off:end].decode("ascii"))
    return exports, imports


lib_exp, lib_imp = inspect_sci(build / "libspace.sci")
api_exp, api_imp = inspect_sci(build / "appapi.sci")
assert not lib_imp, f"libspace.sci has unexpected imports: {sorted(lib_imp)}"
assert not api_imp, f"appapi.sci has unexpected imports: {sorted(api_imp)}"

std_providers = kernel_exports(build / "kernel-standard.bin") | lib_exp | api_exp
min_providers = kernel_exports(build / "kernel-minimal.bin") | lib_exp | api_exp
inflate_exp, inflate_imp = inspect_sci(build / "libinflate.sci")
if inflate_imp:
    raise AssertionError(f"libinflate.sci has unexpected imports: {sorted(inflate_imp)}")
if "inflate_word" not in inflate_exp or "inflate_word" in std_providers:
    raise AssertionError("only libinflate.sci should provide inflate_word")
_, guest_imp = inspect_sci(build / "user-inflate.sci")
if guest_imp != {"inflate_word", "lib-write", "lib-write-dec"}:
    raise AssertionError(f"unexpected user-inflate.sci imports: {sorted(guest_imp)}")
base64_exp, base64_imp = inspect_sci(build / "libbase64.sci")
if base64_imp or base64_exp != {"base64_decode"} or base64_exp & (std_providers | inflate_exp):
    raise AssertionError(f"unexpected libbase64 symbols: {base64_exp}, {base64_imp}")
_, guest_imp = inspect_sci(build / "user-base64.sci")
if guest_imp != {"base64_decode", "lib-write", "lib-write-hex"}:
    raise AssertionError(f"unexpected user-base64.sci imports: {sorted(guest_imp)}")
_, guest_imp = inspect_sci(build / "user-unpack.sci")
if guest_imp != {"base64_decode", "inflate_word", "lib-write", "lib-write-dec"}:
    raise AssertionError(f"unexpected user-unpack.sci imports: {sorted(guest_imp)}")
calc_exp, calc_imp = inspect_sci(build / "libcalc.sci")
other_rust = inflate_exp | base64_exp
if calc_imp or calc_exp != {"calc_evaluate"} or calc_exp & (std_providers | other_rust):
    raise AssertionError(f"unexpected libcalc symbols: {calc_exp}, {calc_imp}")
_, guest_imp = inspect_sci(build / "user-rustcalc.sci")
if guest_imp != {"calc_evaluate", "lib-write", "lib-write-dec", "lib-write-hex"}:
    raise AssertionError(f"unexpected user-rustcalc.sci imports: {sorted(guest_imp)}")
chain_exp, chain_imp = inspect_sci(build / "libchain.sci")
if chain_imp or chain_exp != {"chain_decode_u32"} or chain_exp & (std_providers | other_rust | calc_exp):
    raise AssertionError(f"unexpected libchain symbols: {chain_exp}, {chain_imp}")
_, guest_imp = inspect_sci(build / "user-chain.sci")
if guest_imp != {"chain_decode_u32", "lib-write", "lib-write-dec"}:
    raise AssertionError(f"unexpected user-chain.sci imports: {sorted(guest_imp)}")
generic_exp, generic_imp = inspect_sci(build / "libgeneric.sci")
expected_generic = {
    "generic_trace",
    '#rust-specialization:generic_record:#rust-generic-arguments:[{"Named":"#rust-integer-u8"}]',
    '#rust-specialization:generic_record:#rust-generic-arguments:[{"Named":"#rust-integer-i64"}]',
}
if generic_imp or generic_exp != expected_generic or generic_exp & (std_providers | other_rust | calc_exp | chain_exp):
    raise AssertionError(f"unexpected libgeneric symbols: {generic_exp}, {generic_imp}")
_, guest_imp = inspect_sci(build / "user-generic.sci")
if guest_imp != {"generic_trace", "lib-write", "lib-write-dec"}:
    raise AssertionError(f"unexpected user-generic.sci imports: {sorted(guest_imp)}")
(build / "user-unpack-imports").write_text(str(struct.unpack_from("<8Q", (build / "user-unpack.sci").read_bytes(), 0)[6]))
assert "malloc" in std_providers and "abort" in std_providers, "standard kernel missing malloc/abort"
assert "malloc" in min_providers and "abort" in min_providers, "minimal kernel missing malloc/abort"

common_apps = [
    "app-calc.sci", "app-notes.sci", "app-hd.sci", "app-sysmon.sci", "app-bench.sci",
    "app-files.sci", "app-clock.sci", "app-sum.sci", "app-man.sci", "app-sysinfo.sci",
    "app-grep.sci", "app-wc.sci", "app-tree.sci", "app-diff.sci",
]
std_only = ["user-hello.sci", "user-echo.sci", "user-inflate.sci", "user-base64.sci", "user-unpack.sci", "user-rustcalc.sci", "user-chain.sci", "user-generic.sci", "dynmod.sci", "app-desktop.sci"]

for name, entry in [("window-calc.sci", 0x6D000040), ("window-radix.sci", 0x6E000040),
                    ("window-clocks.sci", 0x6F000040), ("window-calendar.sci", 0x6C000040),
                    ("window-reader.sci", 0x6B000040), ("window-graph.sci", 0x6A000040),
                    ("window-hex.sci", 0x69000040), ("window-monitor.sci", 0x68000040),
                    ("window-tasks.sci", 0x67000040),
                    ("window-settings.sci", 0x66000040), ("window-terminal.sci", 0x65000040),
                    ("window-files.sci", 0x64000040),
                    ("window-editor.sci", 0x63000040)]:
    window = build / name
    _, imports = inspect_sci(window)
    assert not imports, f"{name} imports trusted code: {imports}"
    assert struct.unpack_from("<QQ", window.read_bytes(), 8) == (20, entry)
    std_only.append(name)

for name in common_apps:
    _exp, imps = inspect_sci(build / name)
    missing_std = sorted(imps - std_providers)
    missing_min = sorted(imps - min_providers)
    assert not missing_std, f"{name}: unresolved standard imports: {missing_std}"
    assert not missing_min, f"{name}: unresolved minimal imports: {missing_min}"

for name in std_only:
    _exp, imps = inspect_sci(build / name)
    providers = std_providers | inflate_exp if name == "user-inflate.sci" else std_providers
    if name == "user-base64.sci":
        providers = std_providers | base64_exp
    if name == "user-unpack.sci":
        providers = std_providers | inflate_exp | base64_exp
    if name == "user-rustcalc.sci":
        providers = std_providers | calc_exp
    if name == "user-chain.sci":
        providers = std_providers | chain_exp
    if name == "user-generic.sci":
        providers = std_providers | generic_exp
    missing_std = sorted(imps - providers)
    assert not missing_std, f"{name}: unresolved standard imports: {missing_std}"

print(f"PASS: SCI v2 static manifest & symbol resolution verified across {len(inspected)} modules")
PY

cargo run --quiet --manifest-path "$BUILD_DIR/libbase64/Cargo.toml" >"$BUILD_DIR/base64-host.log"
# The unpack oracle needs both provider crates from the source tree.
cargo run --quiet --locked --manifest-path "$SCRIPT_DIR/../components/guests/unpack-oracle/Cargo.toml" \
  --target-dir "$BUILD_DIR/unpack-oracle" >"$BUILD_DIR/unpack-host.log"

boot_image() (
  local kernel="$1" log="$2" tag="$3"
  local fifo="$BUILD_DIR/fifo-$tag"
  rm -f "$log" "$fifo"
  mkfifo "$fifo"
  qemu-system-x86_64 -kernel "$kernel" -m 256M \
    -device isa-debug-exit,iobase=0xf4 -display none -serial stdio -no-reboot \
    <"$fifo" >"$log" 2>/dev/null &
  local qpid=$!
  trap 'kill "$qpid" 2>/dev/null || true; wait "$qpid" 2>/dev/null || true; rm -f "$fifo"' EXIT
  exec 3>"$fifo"
  for _ in $(seq 1 400); do
    grep -qF "interactive shell" "$log" 2>/dev/null && break
    kill -0 "$qpid" 2>/dev/null || break
    sleep 0.1
  done
  # wait_log PAT [OFFSET] — block until PAT appears after OFFSET in the serial log
  # (type-ahead races lose input when a fixed sleep is shorter than app load +
  # console handoff, and offset avoids matching an earlier invocation's output).
  wait_log() {
    local pat="$1" off="${2:-0}"
    for _ in $(seq 1 200); do
      tail -c +"$((off + 1))" "$log" 2>/dev/null | grep -qF "$pat" && return 0
      kill -0 "$qpid" 2>/dev/null || return 1
      sleep 0.1
    done
    return 1
  }
  run_cmd() {
    local cmd="$1" pat="$2" off
    off=$(wc -c < "$log")
    echo "$cmd" >&3
    wait_log "$pat" "$off" || { echo "FAIL ($tag): $cmd: expected $pat" >&2; tail "$log" >&2; return 1; }
    if [[ $pat == "SCI: DENIED"* ]]; then
      # A previous prompt can arrive after off. Count bytes through this denial instead.
      local LC_ALL=C reply before_denial
      reply=$(tail -c +"$((off + 1))" "$log")
      before_denial=${reply%%"$pat"*}
      off=$((off + ${#before_denial} + ${#pat}))
      wait_log "space> " "$off" || { echo "FAIL ($tag): $cmd: expected prompt after $pat" >&2; tail "$log" >&2; return 1; }
    fi
  }
  "$4"
  echo "halt" >&3
  exec 3>&-
  sleep 0.5
)

exercise_apps() {
  if [ "$tag" = std ]; then
    run_cmd "inflate" "SCI: component returned status 0x0000000000000000"
    grep -qF 'inflate: Space!Space!Space!Space!Space!Space! Adler-32=3876719695' "$log"
    grep -qF 'inflate: corrupt trailer rejected' "$log"
    run_cmd "base64" "SCI: component returned status 0x0000000000000000"
    tr -d '\r' <"$log" | grep '^base64: ' >"$BUILD_DIR/base64-guest.log"
    diff -u "$BUILD_DIR/base64-host.log" "$BUILD_DIR/base64-guest.log"
    run_cmd "unpack" "SCI: component returned status 0x0000000000000000"
    # The loader binds every import record of the two-provider guest.
    bound=$(sed -n '/space> unpack/,/component returned status/p' "$log" | tr -d '\r' | sed -n 's/.*SCI: bound \([0-9]*\) imports.*/\1/p' | head -1)
    [ "$bound" = "$(cat "$BUILD_DIR/user-unpack-imports")" ]
    tr -d '\r' <"$log" | grep '^unpack: ' >"$BUILD_DIR/unpack-guest.log"
    diff -u "$BUILD_DIR/unpack-host.log" "$BUILD_DIR/unpack-guest.log"
    cat "$BUILD_DIR/unpack-guest.log"
    grep -qF 'unpack: eJwLLkhMTlUMxksCAOcSDE8= -> adler32=3876719695 text=Space!Space!Space!Space!Space!Space!' "$log"
  fi
  run_cmd "runapp calc" "calc: integer REPL"
  run_cmd "2+3*4" "calc: 2+3*4 = 14"
  run_cmd "(18-6)/4" "calc: (18-6)/4 = 3"
  run_cmd "7/0" "calc: divide by zero"
  run_cmd "q" "SCI: app-calc exited"
  run_cmd "runapp notes" "notes.txt   1:1"
  # Move between X and Y, backspace X, delete Y, then insert ac before e.
  printf 'hello from vro on spXYe\033[D\033[D\010\033[3~ac' >&3; sleep 1
  local off; off=$(wc -c < "$log")
  printf '\023' >&3; wait_log "SAVED" "$off" || true
  off=$(wc -c < "$log")
  printf '\021' >&3; wait_log "runapp: app-notes returned" "$off" || true
  run_cmd "runapp hd" "hd> "
  run_cmd "notes.txt" "runapp: app-hd returned"
  run_cmd "runapp sum notes.txt" "runapp: app-sum returned"
  run_cmd "runapp sum missing-file.txt" "runapp: app-sum returned"
  run_cmd "runapp man" "runapp: app-man returned"
  run_cmd "runapp man apps" "runapp: app-man returned"
  run_cmd "runapp man caps" "runapp: app-man returned"
  run_cmd "runapp files" "runapp: app-files returned"
  run_cmd "runapp clock" "runapp: app-clock returned"
  run_cmd "runapp sum" "runapp: app-sum returned"
  run_cmd "runapp sysinfo" "runapp: app-sysinfo returned"
  run_cmd "runapp sysmon" "sysmon: kernel state"
  run_cmd "q" "runapp: app-sysmon returned"
  run_cmd "runapp bench" "runapp: app-bench returned"
  run_cmd "runapp grep" "runapp: app-grep returned"
  run_cmd "runapp grep vro notes.txt" "runapp: app-grep returned"
  run_cmd "runapp grep nomatchxyz notes.txt" "runapp: app-grep returned"
  run_cmd "runapp grep vro missing-file.txt" "runapp: app-grep returned"
  run_cmd "runapp grep onlypattern" "runapp: app-grep returned"
  run_cmd "runapp wc" "runapp: app-wc returned"
  run_cmd "runapp wc notes.txt" "runapp: app-wc returned"
  run_cmd "runapp wc missing-file.txt" "runapp: app-wc returned"
  run_cmd "write diff-a alpha" "  written"
  run_cmd "write diff-b beta" "  written"
  run_cmd "write diff-c alpha" "  written"
  # Empty 0-byte file via redirecting an empty directory listing.
  run_cmd "mkdir empty-dir" "  created"
  run_cmd "ls empty-dir > empty.txt" "  redirected to empty.txt"
  run_cmd "runapp wc empty.txt" "runapp: app-wc returned"
  run_cmd "runapp grep foo empty.txt" "runapp: app-grep returned"
  run_cmd "runapp sum empty.txt" "runapp: app-sum returned"
  run_cmd "runapp diff empty.txt empty.txt" "runapp: app-diff returned"
  run_cmd "runapp diff empty.txt diff-b" "runapp: app-diff returned"
  run_cmd "runapp diff diff-b empty.txt" "runapp: app-diff returned"
  # Long (>64B inline threshold) single-line files exercising block-backed I/O.
  local pad100="aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
  run_cmd "write long-a ${pad100} TAILMARK-A" "  written"
  run_cmd "write long-b ${pad100} TAILMARK-B" "  written"
  run_cmd "wc long-a" "runapp: app-wc returned"
  run_cmd "grep TAILMARK-A long-a" "runapp: app-grep returned"
  run_cmd "runapp grep TAILMARK-B long-a" "runapp: app-grep returned"
  run_cmd "runapp diff long-a long-a" "runapp: app-diff returned"
  run_cmd "diff long-a long-b" "runapp: app-diff returned"
  run_cmd "runapp diff" "runapp: app-diff returned"
  run_cmd "runapp diff diff-a diff-c" "runapp: app-diff returned"
  run_cmd "runapp diff diff-a diff-b" "runapp: app-diff returned"
  run_cmd "runapp diff diff-a missing-file.txt" "runapp: app-diff returned"
  run_cmd "runapp diff diff-b" "runapp: app-diff returned"
  # Nested directory subtree + missing-path error + tombstone traversal.
  run_cmd "mkdir sub" "  created"
  run_cmd "mkdir sub/leaf" "  created"
  run_cmd "write sub/leaf/item hi" "  written"
  run_cmd "tree /sub" "runapp: app-tree returned"
  run_cmd "runapp tree /empty-dir" "runapp: app-tree returned"
  run_cmd "runapp tree /no-such-dir" "runapp: app-tree returned"
  # Remove the first created diff file to leave a directory tombstone, then
  # verify tree still traverses subsequent entries past the deleted slot.
  run_cmd "rm diff-a" "  deleted"
  run_cmd "runapp tree" "runapp: app-tree returned"
  if [ "$tag" = "min" ]; then
    run_cmd "runapp desktop" "runapp: unknown app"
  fi
  run_cmd "runapp manx" "runapp: unknown app"
  run_cmd "apps" "usage: runapp"
  # A truncated write would replace the file before the next prompt.
  local data
  data=$(printf '%0242d' 1)
  run_cmd "write proof $data" "  written"
  run_cmd "write proof X$data" "  command too long"
  run_cmd "write proof Y$data$data$data" "  command too long"
  run_cmd "cat proof" "$data"
  run_cmd "write proof recovered" "  written"
  run_cmd "cat proof" "recovered"
  run_cmd "mem | cat" "  heap free:"
  local before
  before=$(grep -F 'kernel heap unallocated:' "$log" | tail -1)
  run_cmd "mem | cat" "  heap free:"
  [[ $(grep -F 'kernel heap unallocated:' "$log" | tail -1) == "$before" ]] || {
    echo "FAIL ($tag): repeated pipe consumed heap" >&2; return 1
  }
  run_cmd "echo lost | cat /absent/child" "  pipe: write failed"
  run_cmd "echo ok | cat proof" "  piped to proof"
  run_cmd "cat proof" "ok"
}

expect_apps() {
  local actual
  actual=$(tr -d '\r' < "$1" | grep -F 'preinstalled dynamic apps:')
  [[ $actual == "  preinstalled dynamic apps:$2" ]] || { echo "FAIL: $1: unexpected catalog: $actual" >&2; exit 1; }
}

exercise_repack() {
  run_cmd "apps" "usage: runapp"
  # Unknown kind, desktop-only kinds, wrong entry with identical grants,
  # malformed export table, absent image, and both mask mismatch directions.
  for app in man sysmon files bench sysinfo tree hd; do
    run_cmd "runapp $app" "runapp: unknown app"
  done
  run_cmd "runapp clock" "runapp: denied (grant mismatch)"
  run_cmd "runapp sum" "runapp: denied (grant mismatch)"
  if grep -qF 'SCI: loading app-' "$log"; then
    echo "FAIL: rejected command reached the runtime loader" >&2
    exit 1
  fi
  run_cmd "write sample one two" "  written"
  run_cmd "runapp wc sample" "runapp: app-wc returned 0x0000000000000000"
  run_cmd "runapp grep two sample" "runapp: app-grep returned 0x0000000000000000"
}

# Reuse exactly the minimal kernel, changing only the packed records. Reverse
# grep/wc to distinguish record order from a filtered built-in catalog.
python3 - "$BUILD_DIR" <<'PY'
from pathlib import Path
import struct, sys

build = Path(sys.argv[1])
for app, offset, value in [('clock', 8, 3), ('sum', 8, 1), ('tree', 40, 0xffffffffffffffff)]:
    image = bytearray((build / f'app-{app}.sci').read_bytes())
    struct.pack_into('<Q', image, offset, value)
    (build / f'bad-{app}.sci').write_bytes(image)

# Put the record table where the original packed Files image placed it.
# The old fixed NVMe mailbox then overlapped a page table during boot.
kernel = (build / 'kernel-standard.bin').read_bytes()
libs = sum((build.joinpath(name).stat().st_size + 4095) & -4096 for name in ('libspace.sci', 'appapi.sci'))
size = 0x56b000 - 0x100000 - libs
assert len(kernel) <= size, 'kernel no longer fits the storage layout regression image'
(build / 'padded-kernel.bin').write_bytes(kernel.ljust(size, b'\0'))
PY
python3 "$SCRIPT_DIR/pack-sci-image.py" "$BUILD_DIR/padded-kernel.bin" "$BUILD_DIR/storage-layout.bin" \
  "7:$BUILD_DIR/libspace.sci" "14:$BUILD_DIR/appapi.sci" >/dev/null
KERNEL_BIN="$BUILD_DIR/storage-layout.bin" BUILD_DIR="$BUILD_DIR/storage-layout" \
  bash "$SCRIPT_DIR/check-qemu-boot-nvme.sh"

python3 "$SCRIPT_DIR/pack-sci-image.py" "$BUILD_DIR/kernel-minimal.bin" "$BUILD_DIR/repacked.bin" \
  "7:$BUILD_DIR/libspace.sci" "14:$BUILD_DIR/appapi.sci" \
  "99:$BUILD_DIR/app-man.sci" "54:$BUILD_DIR/app-sysmon.sci" "55:$BUILD_DIR/app-files.sci" \
  "13:$BUILD_DIR/app-sysinfo.sci" "52:$BUILD_DIR/bad-tree.sci" \
  "16:$BUILD_DIR/bad-clock.sci" "17:$BUILD_DIR/bad-sum.sci" \
  "51:$BUILD_DIR/app-wc.sci" "50:$BUILD_DIR/app-grep.sci" >/dev/null
repacked="$BUILD_DIR/repacked.log"
boot_image "$BUILD_DIR/repacked.bin" "$repacked" repacked exercise_repack
expect_apps "$repacked" ' wc grep'
grep -qF 'wc: sample lines=0 words=2 bytes=7 longest-line-bytes=7' "$repacked"
grep -qF 'grep: 1 match(es) in sample' "$repacked"
echo 'PASS: repacked minimal kernel lists wc grep, refuses invalid apps before load and launches both'

exercise_missing_inflate() {
  run_cmd "inflate" "SCI: DENIED unresolved import inflate_word"
  run_cmd "base64" "SCI: DENIED unresolved import base64_decode"
  run_cmd "unpack" "SCI: DENIED unresolved import"
  if grep -qF 'SCI: domain ' "$log"; then
    echo 'FAIL: mapped a guest before resolving its Rust import' >&2
    exit 1
  fi
}
python3 "$SCRIPT_DIR/pack-sci-image.py" "$BUILD_DIR/kernel-standard.bin" "$BUILD_DIR/no-inflate-lib.bin" \
  "7:$BUILD_DIR/libspace.sci" "75:$BUILD_DIR/user-inflate.sci" "77:$BUILD_DIR/user-base64.sci" \
  "78:$BUILD_DIR/user-unpack.sci" >/dev/null
boot_image "$BUILD_DIR/no-inflate-lib.bin" "$BUILD_DIR/no-inflate-lib.log" missing exercise_missing_inflate

# With one Rust provider present and the other absent, the kept command still
# runs and unpack is still refused: one guest needs both providers.
exercise_one_provider() {  # kept command, missing import, absent library
  local before
  run_cmd "$1" "SCI: component returned status 0x0000000000000000"
  before=$(wc -c <"$log")
  run_cmd "unpack" "SCI: DENIED unresolved import $2"
  # The kept command maps a domain earlier in the log, so look only at the unpack command's part.
  if tail -c +"$((before + 1))" "$log" | grep -qF 'SCI: domain '; then
    echo "FAIL: mapped the unpack domain before refusing $3" >&2
    exit 1
  fi
  if tail -c +"$((before + 1))" "$log" | grep -qF 'unpack: '; then
    echo "FAIL: unpack produced output without $3" >&2
    exit 1
  fi
}
exercise_missing_inflate_only() { exercise_one_provider base64 inflate_word libinflate; }
python3 "$SCRIPT_DIR/pack-sci-image.py" "$BUILD_DIR/kernel-standard.bin" "$BUILD_DIR/no-inflate-only.bin" \
  "7:$BUILD_DIR/libspace.sci" "76:$BUILD_DIR/libbase64.sci" "77:$BUILD_DIR/user-base64.sci" \
  "78:$BUILD_DIR/user-unpack.sci" >/dev/null
boot_image "$BUILD_DIR/no-inflate-only.bin" "$BUILD_DIR/no-inflate-only.log" missing-inflate exercise_missing_inflate_only

exercise_missing_base64_only() { exercise_one_provider inflate base64_decode libbase64; }
python3 "$SCRIPT_DIR/pack-sci-image.py" "$BUILD_DIR/kernel-standard.bin" "$BUILD_DIR/no-base64-only.bin" \
  "7:$BUILD_DIR/libspace.sci" "74:$BUILD_DIR/libinflate.sci" "75:$BUILD_DIR/user-inflate.sci" \
  "78:$BUILD_DIR/user-unpack.sci" >/dev/null
boot_image "$BUILD_DIR/no-base64-only.bin" "$BUILD_DIR/no-base64-only.log" missing-base64 exercise_missing_base64_only

boot_image "$BUILD_DIR/standard.bin" "$SERIAL_STD" std exercise_apps

# One changed byte in a copy of the image must change exactly one unpack result.
python3 - "$BUILD_DIR" <<'PY'
import sys
from pathlib import Path

build = Path(sys.argv[1])
image = (build / "standard.bin").read_bytes()
# The first input, stored as one NUL-terminated string in user-unpack.sci.
anchor = b"eJwLLkhMTlUMxksCAOcSDE8=\0"
if image.count(anchor) != 1:
    raise SystemExit(f"expected the first unpack input once in standard.bin, found {image.count(anchor)}")
changed = image.replace(anchor, b"eJwLLkhMTlUMxksCAOcSDF8=\0")
if sum(before != after for before, after in zip(image, changed)) != 1:
    raise SystemExit("the unpack control must change exactly one byte")
(build / "unpack-changed.bin").write_bytes(changed)
PY
cargo run --quiet --locked --manifest-path "$SCRIPT_DIR/../components/guests/unpack-oracle/Cargo.toml" \
  --target-dir "$BUILD_DIR/unpack-oracle" -- eJwLLkhMTlUMxksCAOcSDF8= >"$BUILD_DIR/unpack-changed-host.log"
exercise_changed_unpack() {
  run_cmd "unpack" "SCI: component returned status 0x0000000000000000"
  tr -d '\r' <"$log" | grep '^unpack: ' >"$BUILD_DIR/unpack-changed-guest.log"
}
boot_image "$BUILD_DIR/unpack-changed.bin" "$BUILD_DIR/unpack-changed.log" changed exercise_changed_unpack
python3 - "$BUILD_DIR" <<'PY'
import sys
from pathlib import Path

build = Path(sys.argv[1])


def lines(name):
    return (build / name).read_text().splitlines()


guest, changed = lines("unpack-guest.log"), lines("unpack-changed-guest.log")
differences = [(before, after) for before, after in zip(guest, changed) if before != after]
if len(guest) != len(changed) or len(differences) != 1:
    raise SystemExit(f"expected one changed unpack line, found {differences}")
if differences[0][1] != lines("unpack-changed-host.log")[0]:
    raise SystemExit(f"changed guest line differs from host Rust: {differences[0][1]!r}")
print(f"PASS: one changed image byte changes one unpack result: {differences[0][1]}")
PY

boot_image "$BUILD_DIR/minimal.bin" "$SERIAL_MIN" min exercise_apps
grep -qF 'SCI: library registered at 0x000000003d000040' "$SERIAL_STD"
grep -qF 'SCI: library registered at 0x000000003c000040' "$SERIAL_STD"
if grep -qF 'SCI: library registered at 0x000000003c000040' "$SERIAL_MIN"; then
  echo 'FAIL: minimal image registered libbase64' >&2
  exit 1
fi
if grep -qF 'SCI: library registered at 0x000000003d000040' "$SERIAL_MIN"; then
  echo 'FAIL: minimal image registered libinflate' >&2
  exit 1
fi
common=' calc notes hd sysmon bench files clock sum man sysinfo grep wc tree diff'
expect_apps "$SERIAL_STD" "$common desktop"
expect_apps "$SERIAL_MIN" "$common"

for marker in \
  "SCI: library registered at 0x000000003f000040" \
  "SCI: library registered at 0x000000003e000040" \
  "calc: integer REPL" \
  "SCI: app-calc exited 0x0000000000000000" \
  "calc: 2+3*4 = 14" \
  "calc: (18-6)/4 = 3" \
  "calc: divide by zero" \
  "SAVED" \
  "hello from vro on space" \
  "notes: closed" \
  "68 65 6c 6c 6f" \
  "hd: dumped" \
  "sum: notes.txt 23 bytes crc32 0x4649c89d" \
  "sum: missing-file.txt not found" \
  "man: Space application platform manual, APP-API v1" \
  "sections: apps, api, caps" \
  "graphical desktop shell (orbit | alpenglowed)" \
  "bit0 serial console   bit1 filesystem read/write" \
  "runapp: app-man returned 0x0000000000000000" \
  "files: wrote files-demo.txt" \
  "files: read-back verified 46 bytes" \
  "files: cleaned up" \
  "files: ok" \
  "runapp: app-files returned 0x0000000000000000" \
  "clock: 20" \
  "(uptime " \
  "runapp: app-clock returned 0x0000000000000000" \
  "sum: self-test total 65568" \
  "sum: self-test fnv1a 0x08237194" \
  "sum: ok" \
  "runapp: app-sum returned 0x0000000000000000" \
  "app-sysinfo: granted caps 0x0000000000000001" \
  "runapp: app-sysinfo returned 0x308662a96818da74" \
  "sysmon: kernel state" \
  "heap free:" \
  "bench: found 9592 primes" \
  "runapp: app-bench returned 0x0000000000002578" \
  "grep: self-test matched 2 lines" \
  "grep: 1 match(es) in notes.txt" \
  "grep: 0 match(es) in notes.txt" \
  "grep: 0 match(es) in empty.txt" \
  "grep: 1 match(es) in long-a" \
  "grep: 0 match(es) in long-a" \
  "grep: cannot read missing-file.txt" \
  "grep: usage: runapp grep <pattern> <file>" \
  "runapp: app-grep returned 0x0000000000000000" \
  "runapp: app-grep returned 0x0000000000000001" \
  "wc: self-test lines=3 words=6 bytes=36 longest-line-bytes=16" \
  "wc: notes.txt lines=0 words=5 bytes=23 longest-line-bytes=23" \
  "wc: empty.txt lines=0 words=0 bytes=0 longest-line-bytes=0" \
  "wc: long-a lines=0 words=2 bytes=111 longest-line-bytes=111" \
  "wc: cannot read missing-file.txt" \
  "runapp: app-wc returned 0x0000000000000000" \
  "runapp: app-wc returned 0x0000000000000001" \
  "sum: empty.txt 0 bytes crc32 0x00000000" \
  "tree: /sub" \
  "|-- leaf/" \
  "|  |-- item (2 B)" \
  "tree: 1 dirs, 1 files" \
  "tree: /empty-dir" \
  "tree: 0 dirs, 0 files" \
  "tree: not found: /no-such-dir" \
  "tree: /" \
  "|-- diff-b (4 B)" \
  "|-- diff-c (5 B)" \
  "runapp: app-tree returned 0x0000000000000000" \
  "runapp: app-tree returned 0x0000000000000001" \
  "diff: self-test found 2 difference(s)" \
  "diff: identical" \
  "diff: 1 difference(s)" \
  "diff: cannot read missing-file.txt" \
  "diff: usage: runapp diff <fileA> <fileB>" \
  "runapp: app-diff returned 0x0000000000000000" \
  "runapp: app-diff returned 0x0000000000000001" \
  "runapp: unknown app (try: apps)"; do
  grep -qF "$marker" "$SERIAL_STD" || { echo "MISSING (standard): $marker" >&2; exit 1; }
  grep -qF "$marker" "$SERIAL_MIN" || { echo "MISSING (minimal): $marker" >&2; exit 1; }
done

# Assert exact app-output parity between standard.bin and minimal.bin across
# all deterministic CLI apps (calc, grep, wc, tree, diff, sum, man, files, sysinfo).
# The only expected difference is the root `tree: /` summary having +1 file in
# standard.bin because boot-time `test-sci-loader` writes `/test.sci`.
python3 - "$SERIAL_STD" "$SERIAL_MIN" <<'PY'
import pathlib, re, sys

prefixes = ("calc:", "grep:", "wc:", "tree:", "diff:", "sum:", "man:", "files:", "app-sysinfo:")


def extract(path: str) -> list[str]:
    out = []
    for raw in pathlib.Path(path).read_text(errors="replace").splitlines():
        line = raw.strip()
        if line.startswith(prefixes):
            out.append(line)
    return out


std_lines = extract(sys.argv[1])
min_lines = extract(sys.argv[2])
assert len(std_lines) == len(min_lines), f"parity length mismatch: std={len(std_lines)} min={len(min_lines)}"
root_tree_delta = 0
for idx, (a, b) in enumerate(zip(std_lines, min_lines)):
    if a == b:
        continue
    ma = re.fullmatch(r"tree: (\d+) dirs, (\d+) files", a)
    mb = re.fullmatch(r"tree: (\d+) dirs, (\d+) files", b)
    if ma and mb and ma.group(1) == mb.group(1) and int(ma.group(2)) == int(mb.group(2)) + 1:
        root_tree_delta += 1
        continue
    print(f"FAIL: standard vs minimal app-output parity mismatch at line {idx}:\n  std={a!r}\n  min={b!r}", file=sys.stderr)
    sys.exit(1)
assert root_tree_delta == 1, f"expected exactly 1 root tree delta (+1 test.sci in standard), got {root_tree_delta}"
print(f"PASS: standard/minimal parity verified ({len(std_lines)} deterministic app output lines)")
PY
for log in "$SERIAL_STD" "$SERIAL_MIN"; do
  grep -qE "SCI: kernel exports registered: [0-9]+" "$log" \
    || { echo "MISSING: kernel exports registered in $log" >&2; exit 1; }
  if grep -qF "SCI: DENIED" "$log" 2>/dev/null; then
    echo "FAIL: unexpected SCI denial in $log:" >&2
    grep -nF "SCI: DENIED" "$log" >&2
    exit 1
  fi
done

# The standard image runs the boot-time dynmod (chained-module demo); the
# minimal image deliberately does not load runtime display/input components
# and does not ship app-desktop.sci.
grep -qF "SCI: loading dynmod" "$SERIAL_STD" \
  || { echo "MISSING (standard): dynmod boot load" >&2; exit 1; }
if grep -qF "SCI: loading input" "$SERIAL_MIN" 2>/dev/null; then
  echo "FAIL: minimal image loaded input component" >&2
  exit 1
fi
if grep -qF "SCI: loading app-desktop" "$SERIAL_MIN"; then
  echo "FAIL: minimal image attempted to load absent desktop" >&2
  exit 1
fi

echo "PASS: standard + minimal images boot; all SCI v2 manifests, imports, and preinstalled dynamic apps verified"
