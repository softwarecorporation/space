#!/usr/bin/env python3
"""Verify SCI v1/v2 denials, one-shot teardown and registry saturation.

Executes the production loader routines (`sci-image-acceptable`,
`sci-register-library`, `sci-load-runtime-component`, `sci-load`,
`sci-bind-imports`, `dyn-register-image-exports`) across default/lean/harden
profiles to prove bad manifests, oversized/truncated images, misaligned entries,
undeclared capability requests, and unresolved imports are denied before entry
without leaking minted capabilities or registered component objects.
"""
import argparse
import json
from pathlib import Path
import re
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--in", dest="compiler", required=True)
args = parser.parse_args()

root = Path(__file__).resolve().parent.parent
loader = (root / "components/runtime/sci-loader.in").read_text()
mouse = (root / "components/devices/mouse.in").read_text()
libc = (root / "components/core/libc.in").read_text()
objects = (root / "components/core/object.in").read_text()
instance = (root / "components/runtime-instance.in").read_text()
image_view = (root / "components/runtime-image-view.in").read_text()
validation = (root / "components/sci-validate.in").read_text().replace("package space.kernel", "")
bindings = (root / "components/runtime-link-validation.in").read_text().replace("package space.kernel", "")

names = [
    "strcmp",
    "cap-mint",
    "cap-revoke",
    "ps2-seat-open",
    "ps2-seat-close",
    "runtime-instance-close-seat",
    "dyn-str-eq",
    "runtime-instance-new",
    "runtime-instance-dispose",
    "runtime-instance-image-check-boot",
    "sci-image-acceptable",
    "dyn-resolve-idx",
    "dyn-ensure-tables",
    "dyn-add",
    "dyn-map-provider",
    "dyn-map-image",
    "sci-v2-table-valid",
    "sci-v2-name-valid",
    "sci-v2-exports-valid",
    "dyn-register-image-exports",
    "sci-register-library",
    "sci-bind-imports",
    "runtime-instance-code-fits",
    "runtime-instance-layout-fits",
    "sci-load-runtime-component",
    "sci-run-guest",
    "sci-load",
]

functions = [validation, bindings, mouse[mouse.index("var ps2-ring:"):mouse.index("fn ps2-capture(")]]
for name in names:
    module = libc if name == "strcmp" else loader
    if name == "runtime-instance-image-check-boot":
        module = image_view
    elif name.startswith("ps2-") or name == "runtime-instance-close-seat":
        module = mouse
    elif name in ("runtime-instance-new", "runtime-instance-dispose"):
        module = instance
    elif name.startswith("cap-"):
        module = objects
    start = module.index("fn " + name + "(")
    open_brace = module.index("{", start)
    depth = 1
    idx = open_brace + 1
    while idx < len(module) and depth > 0:
        if module[idx] == "{":
            depth += 1
        elif module[idx] == "}":
            depth -= 1
        idx += 1
    body = module[start:idx]
    # Some diagnostics share a line with a return. Strip only the call.
    body = re.sub(r"serial-[\w-]+\((?:[^()\n]|\([^()\n]*\))*\);?", "", body)
    body = re.sub(r"^\s*mem-fill64\(.*\)\s*$\n?", "", body, flags=re.MULTILINE)
    body = body.replace('"sci-guest"', "7000")
    functions.append(body)

source = "var memory:[Int]=[" + ",".join(["0"] * 32768) + "];\n" + """
const MEM = 32768;
const SCI-MAGIC = 0x5343490000000001;
const SCI-MAGIC-V2 = 0x5343490000000002;
const SCI-V2-HEADER = 64;
const SCI-V2-EXPORT-COUNT = 32;
const SCI-V2-EXPORT-TABLE = 40;
const SCI-V2-IMPORT-COUNT = 48;
const SCI-V2-IMPORT-TABLE = 56;
const SCI-V2-NAME-MAX = 255;
const SCI-LIB-GRANTS = 0;
const SCI-GUEST-GRANTS = 1;
const DYN-MAX-EXPORTS = 8;
const COMP-HEAP-VIRT = 0x50000000;
const COMP-HEAP-SIZE = 4096;
const COMP-SHARED-VIRT = 0x51000000;
const COMP-PIXEL-VIRT = 0x52000000;
const IMG = 1024;
const SIZE = 512;
const ENTRY = 0x40000040;
const ENTRY-V1 = 0x40000020;

var dyn-name-tab: Int = 0;
var dyn-fn-tab: Int = 0;
var dyn-prov-phys: Int = 0;
var dyn-prov-base: Int = 0;
var dyn-prov-size: Int = 0;
var dyn-library: Int = 0;
var dyn-library-scratch: Int = 0;
var dyn-count: Int = 0;
var dyn-capacity: Int = 0;
var lib-phys: Int = 0;
var lib-entry: Int = 0;
var lib-size: Int = 0;
var lib-registered: Int = 0;
var sci-sync-ring-unit: Int = 0;
var sci-sync-page: Int = 0;
var sci-sync-domain: Int = 0;
var sci-sync-grants: Int = 0;
var sci-sync-pixel-phys: Int = 0;
var sci-sync-pixel-size: Int = 0;
var sci-sync-pixel-pool: Int = 0;
var sci-sync-entry: Int = 0;
var sci-sync-code-start: Int = 0;
var sci-sync-code-end: Int = 0;
var sci-sync-info: Int = 0;
var sci-sync-cap: Int = -1;
var sci-sync-object: Int = 0;
var sci-sync-handle: Int = 0;
var runtime-instance-last-handle: Int = 0;
var runtime-instance-binding: Int = 0;
var runtime-instance-active: Int = 0;
var runtime-instance-live: Int = 0;
var runtime-instance-launch-guard: Int = 0;
var runtime-instance-launch-flags: Int = 0;
var runtime-instance-catalog: Int = 0;
var runtime-aborted: Int = 0;
const runtime-instance-malloc = 111;
const runtime-instance-calloc = 222;
const runtime-instance-realloc = 333;
const runtime-instance-free = 444;
const RUNTIME-INSTANCE-LIVE = 0x52554E54494D4531;
const RUNTIME-INSTANCE-ALLOCATIONS = 472;
const NATIVE-PROTECTED-KIND = 1;
const SCI-CANVAS-BYTES = 1179648;
var domain-current: Int = 0;
var domain-clone-owned: Int = 0;
var domain-user-owned: Int = 0;
fn cr3-read() -> Int { return 0; }
fn cli() -> Void { return; }
fn sti() -> Void { return; }
var comp-entry-arg: Int = 0;
var comp-cap-info-arg: Int = 0;
var comp-domain-arg: Int = 0;
var comp-thread-wrapper: Int = 0;
var root-realm: Int = 1;
var graph-reader: Int = 0;
var current-cap: Int = 0;
const BOOT-IMAGE-APP-DESKTOP = 49;
fn cap-graph() -> Int { return 8; }
fn cap-check(i: Int, target: Int, rights: Int) -> Int { return 0; }
fn boot-image-find(kind: Int) -> Int { return 0; }

var heap: Int = 8192;
const cap-table-base = 2048;
const cap-table-cap = 16;
var cap-count: Int = 0;
const domain-table = 2560;
const DOMAIN-ACTIVE = 1;
var domain-count: Int = 1;
var active-comps: Int = 0;
var domain-creates: Int = 0;
var invoke-calls: Int = 0;
var enter-user-calls: Int = 0;
var boot-size: Int = SIZE;
var active-frames: Int = 0;

fn load8(p: Int) -> Int { if p < 0 || p >= MEM { return 0; } return memory[p]; }
fn store8(p: Int, v: Int) -> Void { if p >= 0 && p < MEM { memory[p] = v & 255; } return; }
fn load64(p: Int) -> Int {
  let v = 0; let i = 7;
  while i >= 0 { v = (v << 8) | load8(p + i); i -= 1; }
  return v;
}
fn store64(p: Int, v: Int) -> Void {
  let i = 0;
  while i < 8 { store8(p + i, (v >> (i * 8)) & 255); i += 1; }
  return;
}
fn store32(p: Int, v: Int) -> Void {
  let i = 0;
  while i < 4 { store8(p + i, (v >> (i * 8)) & 255); i += 1; }
  return;
}
fn alloc(n: Int) -> Int { let p = heap; heap += n; return p; }
fn frame-alloc() -> Int { active-frames += 1; return alloc(4096); }
fn frame-free(p: Int) -> Void { active-frames -= 1; return; }
fn chan-heap-free(p: Int) -> Void { return; }
fn cap-memory() -> Int { return 4; }
fn cap-display() -> Int { return 16; }
fn component-register(name: Int, entry: Int, req: Int) -> Int { active-comps += 1; return alloc(64); }
fn component-publish(c: Int, d: Int) -> Void { invoke-calls += 1; return; }
fn component-unregister(c: Int) -> Void { active-comps -= 1; return; }
fn active-caps() -> Int {
  let i = 0; let live = 0;
  while i < cap-count { if load64(cap-table-base + i * 16) != 0 { live += 1; } i += 1; }
  return live;
}
fn obj-id(o: Int) -> Int { return o; }
fn obj-link(a: Int, b: Int) -> Void { return; }
fn domain-create() -> Int { domain-creates += 1; domain-clone-owned = 2; return domain-creates; }
fn domain-destroy-clone-owned(d: Int) -> Int { domain-clone-owned = 0; return 0; }
fn domain-destroy-user(d: Int) -> Int {
  if d != 1 || domain-user-owned != 2 || load64(domain-table + 32) != DOMAIN-ACTIVE { return -1; }
  domain-user-owned = 0;
  store64(domain-table + 24, 0); store64(domain-table + 32, 0); store64(domain-table + 40, -1);
  return 0;
}
fn domain-create-user() -> Int {
  if domain-user-owned != 0 { return -1; }
  domain-creates += 1; domain-user-owned = 2; return 1;
}
fn domain-set-cap(d: Int, c: Int) -> Void {
  domain-count = d + 1;
  store64(domain-table + d * 24, 4096);
  store64(domain-table + d * 24 + 8, DOMAIN-ACTIVE);
  store64(domain-table + d * 24 + 16, c);
  return;
}
fn domain-map-user-code(d: Int, v: Int, p: Int) -> Void { return; }
fn domain-map-user-data(d: Int, v: Int, p: Int) -> Void { return; }
fn domain-create-shared-page(a: Int, b: Int, c: Int, d: Int) -> Int { active-frames += 1; return 4096; }
fn sci-sync-pixels(domain: Int, pool: Int) -> Int { return 0; }
fn domain-get-current() -> Int { return domain-current; }
fn domain-switch(d: Int) -> Void { domain-current = d; return; }
fn sci-display-cap-info(a: Int, b: Int) -> Void { return; }
var sci-seat-close-hook: Int = 0;
var old-owner-id: Int = 0;
var keyboard-closes: Int = 0;
var master: Int = 255;
var slave: Int = 255;
fn desktop-caller(d: Int) -> Int { return d; }
fn irq-save() -> Int { return 0; }
fn irq-restore(flags: Int) -> Void { return; }
fn sys-chan-retire(owner: Int, grant: Int) -> Void { return; }
fn inb(port: Int) -> Int { if port == 0x21 { return master; } return slave; }
fn outb(port: Int, v: Int) -> Void { if port == 0x21 { master = v; } else { slave = v; } }
fn ps2-capture() -> Void { return; }
fn vk-open() -> Void { return; }
fn vk-close() -> Void { if ps2-owner != 0 && ps2-owner == domain-current { keyboard-closes += 1; } }
fn invoke1(hook: Int, id: Int) -> Int {
  if hook != runtime-instance-close-seat { return -1; }
  return runtime-instance-close-seat(id);
}
fn runtime-invoke-entry(entry: Int, info: Int) -> Int {
  invoke-calls += 1;
  if ps2-ring == 0 { return 0; }
  if ps2-seat-open() != 0 { return -1; }
  old-owner-id = ps2-owner-id;
  runtime-aborted = 1;
  return 134;
}
fn runtime-instance-image-boot-size(image: Int) -> Int { return boot-size; }
fn runtime-instance-image-report-import(port: Int, image: Int) -> Void { return; }
fn runtime-instance-component(name: Int, entry: Int, req: Int) -> Int { return component-register(name,entry,req); }
fn runtime-instance-cap(c: Int, req: Int) -> Int { return cap-mint(c,req); }
fn runtime-instance-release-component(c: Int) -> Int { component-unregister(c); return 0; }
fn runtime-instance-release-cap(idx: Int, c: Int) -> Int { cap-revoke(idx); return 0; }
fn runtime-instance-canvas-profile(image: Int, header: Int, size: Int, req: Int, sync: Int) -> Int { return 0; }
fn runtime-instance-canvas-admit(port: Int, size: Int) -> Int { return 0; }
fn runtime-instance-canvas-new(state: Int) -> Int { return 0; }
fn runtime-instance-alias(state: Int, virt: Int, a: Int, b: Int) -> Void { return; }
fn runtime-instance-detach-aliases(state: Int) -> Void { return; }
fn runtime-instance-pixels-release(state: Int) -> Int { return 0; }
fn runtime-instance-protected-valid(state: Int) -> Int { return 0; }
fn runtime-instance-protected-dispose(state: Int) -> Int { return -1; }
fn runtime-instance-patch32(state: Int, offset: Int, value: Int) -> Int { return 0; }
fn runtime-instance-retain(state: Int, entry: Int) -> Int { return 0; }
fn runtime-instance-pixel-bytes(state: Int) -> Int { return 0; }
fn domain-enter-user(entry: Int, info: Int, d: Int) -> Int { enter-user-calls += 1; return 0; }
fn thr-create(entry: Int) -> Int { return 1; }
fn preempt-register-component(port: Int, entry: Int, info: Int, d: Int, sp: Int) -> Void { invoke-calls += 1; return; }
""" + "\n".join(functions) + """
fn reset() -> Void {
  let i = 0; while i < heap { memory[i] = 0; i += 1; }
  heap = 8192;
  boot-size = SIZE;
  dyn-name-tab = 0; dyn-count = 0; dyn-capacity = 0;
  lib-phys = 0; lib-entry = 0; lib-size = 0; lib-registered = 0;
  cap-count = 0; active-comps = 0; domain-creates = 0; domain-count = 1;
  domain-clone-owned = 0; domain-user-owned = 0;
  invoke-calls = 0; enter-user-calls = 0;
  dyn-ensure-tables(1);
  // Register single known provider symbol "ok"
  store8(7000, 111); store8(7001, 107); store8(7002, 0);
  dyn-add(7000, 0x101000, 0, 0, 0);
  // Name "bad" after the import table and a call opcode at site 16.
  store8(IMG + 336, 98); store8(IMG + 337, 97); store8(IMG + 338, 100); store8(IMG + 339, 0);
  store8(IMG + 64 + 16, 0xE8);
  return;
}

fn write-v2(caps: Int, entry: Int, size: Int, exp-c: Int, exp-o: Int, imp-c: Int, imp-o: Int) -> Void {
  store64(IMG + 0, SCI-MAGIC-V2);
  store64(IMG + 8, caps);
  store64(IMG + 16, entry);
  store64(IMG + 24, size);
  store64(IMG + SCI-V2-EXPORT-COUNT, exp-c);
  store64(IMG + SCI-V2-EXPORT-TABLE, exp-o);
  store64(IMG + SCI-V2-IMPORT-COUNT, imp-c);
  store64(IMG + SCI-V2-IMPORT-TABLE, imp-o);
  return;
}

fn main() -> Int {
  // 1. sci-image-acceptable boundary matrix
  if sci-image-acceptable(64, ENTRY, 64) != 0 { return 1; }
  if sci-image-acceptable(64, ENTRY, 0) != 0 { return 2; }
  if sci-image-acceptable(64, ENTRY, -1) != 0 { return 3; }
  if sci-image-acceptable(64, ENTRY, 0x200001) != 0 { return 4; }
  if sci-image-acceptable(64, 32, 128) != 0 { return 5; }
  if sci-image-acceptable(64, ENTRY + 1, 128) != 0 { return 6; }
  if sci-image-acceptable(32, ENTRY-V1, 32) != 0 { return 7; }
  if sci-image-acceptable(32, ENTRY-V1, 64) != 1 { return 8; }
  if sci-image-acceptable(64, ENTRY, 128) != 1 { return 9; }

  // 2. sci-register-library negative cases
  reset();
  if sci-register-library(1, 0) != -1 || lib-registered != 0 { return 10; }
  write-v2(0, ENTRY, SIZE, 0, SIZE, 0, SIZE);
  if sci-register-library(1, IMG) != 0 || lib-registered != 1 { return 15; }
  reset();
  write-v2(0, ENTRY, SIZE, 0, SIZE, 0, SIZE);
  store64(IMG, SCI-MAGIC); // v1 magic refused for library
  if sci-register-library(1, IMG) != -1 || lib-registered != 0 { return 11; }
  reset();
  write-v2(1, ENTRY, SIZE, 0, SIZE, 0, SIZE); // non-zero required cap denied
  if sci-register-library(1, IMG) != -1 || lib-registered != 0 { return 12; }
  reset();
  write-v2(0, ENTRY, 64, 0, 64, 0, 64); // bare header (no code) denied
  if sci-register-library(1, IMG) != -1 || lib-registered != 0 { return 13; }
  reset();
  write-v2(0, ENTRY + 8, SIZE, 0, SIZE, 0, SIZE); // misaligned entry denied
  if sci-register-library(1, IMG) != -1 || lib-registered != 0 { return 14; }

  // 3. sci-load-runtime-component negative cases + zero leaks
  reset();
  if sci-load-runtime-component(1, 0, 7000, 1, 1, 0) != -1 || invoke-calls != 0 { return 20; }
  reset();
  write-v2(1, ENTRY, SIZE, 0, SIZE, 0, SIZE);
  store64(IMG, 0x5343490000000099); // bad magic
  if sci-load-runtime-component(1, IMG, 7000, 1, 1, 0) != -1 || invoke-calls != 0 || domain-creates != 0 { return 21; }
  reset();
  write-v2(1, ENTRY, 64, 0, 64, 0, 64); // truncated v2
  if sci-load-runtime-component(1, IMG, 7000, 1, 1, 0) != -1 || invoke-calls != 0 || domain-creates != 0 { return 22; }
  reset();
  write-v2(1, ENTRY + 16, SIZE, 0, SIZE, 0, SIZE); // misaligned entry
  if sci-load-runtime-component(1, IMG, 7000, 1, 1, 0) != -1 || invoke-calls != 0 || domain-creates != 0 { return 23; }
  reset();
  write-v2(7, ENTRY, SIZE, 0, SIZE, 0, SIZE); // requests caps 0x7 when only 0x1 granted
  if sci-load-runtime-component(1, IMG, 7000, 1, 1, 0) != -1 || invoke-calls != 0 || domain-creates != 0 || active-caps() != 0 || active-comps != 0 { return 24; }
  // Boot images fail preflight; the same raw image must unwind an owned launch.
  reset();
  write-v2(1, ENTRY, SIZE, 0, 320, 1, 320);
  store64(IMG + 320, 336); store64(IMG + 328, 16); // imports "bad"
  if runtime-instance-image-valid(IMG, SIZE) != 1 { return 16; }
  if sci-load-runtime-component(1, IMG, 7000, 1, 1, 0) != -1 || invoke-calls != 0 || active-caps() != 0 || active-comps != 0 { return 25; }
  if domain-creates != 0 { return 17; }
  boot-size = 0;
  if sci-load-runtime-component(1, IMG, 7000, 1, 1, 0) != -1 || invoke-calls != 0 || active-caps() != 0 || active-comps != 0 { return 27; }
  if domain-creates != 1 || domain-clone-owned != 0 || runtime-instance-live != 0 || active-frames != 0 { return 28; }
  // Only asynchronous providers register exports after allocation.
  reset();
  write-v2(1, ENTRY, SIZE, 1, 320, 0, SIZE);
  store64(IMG + 320, 9999); store64(IMG + 328, 0); // out-of-bounds export name
  if sci-load-runtime-component(1, IMG, 7000, 1, 1, 0) != -1 || invoke-calls != 0 || active-caps() != 0 || active-comps != 0 { return 26; }
  if domain-creates != 0 { return 18; }
  boot-size = 0;
  if sci-load-runtime-component(1, IMG, 7000, 1, 0, 0) != -1 || invoke-calls != 0 || active-caps() != 0 || active-comps != 0 { return 29; }
  if domain-creates != 1 || domain-clone-owned != 0 || dyn-count != 1 { return 19; }

  // A wrapper can be clear of the heap while its leaf occupies a page the
  // loader needs. Refuse before allocation, even for a non-owned provider.
  reset();
  write-v2(1, ENTRY, SIZE, 0, 320, 1, 320);
  store64(IMG + 320, 336); store64(IMG + 328, 16);
  dyn-add(IMG + 336, 0x35000040, 4096, 0x35000000, 128);
  dyn-add(7000, COMP-HEAP-VIRT + 64, 16384, COMP-HEAP-VIRT, 128);
  store64(dyn-library + 8, 7200); store64(7200, 2); store64(7208, 1); store64(7216, 2);
  let leaf = dyn-prov-base + 16;
  let allocated = heap;
  if sci-load-runtime-component(1, IMG, 7000, 1, 0, 0) != -1 || domain-creates != 0 || heap != allocated { return 51; }
  store64(leaf, COMP-SHARED-VIRT - 4096); store64(dyn-prov-size + 16, 4097);
  if sci-load-runtime-component(1, IMG, 7000, 1, 1, 0) != -1 || domain-creates != 0 || heap != allocated { return 52; }
  store64(leaf, COMP-PIXEL-VIRT); store64(dyn-prov-size + 16, 128);
  store64(IMG + 8, 20);
  if sci-load-runtime-component(1, IMG, 7000, 20, 1, 0) != -1 || domain-creates != 0 || heap != allocated { return 53; }
  if load64(IMG + 81) != 0 || invoke-calls != 0 { return 54; }
  store64(leaf, COMP-PIXEL-VIRT + SCI-CANVAS-BYTES - 4096);
  if runtime-instance-layout-fits(IMG, 64, SCI-CANVAS-BYTES) != 0 { return 57; }
  store64(leaf, COMP-PIXEL-VIRT + SCI-CANVAS-BYTES);
  if runtime-instance-layout-fits(IMG, 64, SCI-CANVAS-BYTES) != 1 { return 58; }
  store64(IMG + 16, COMP-HEAP-VIRT + 64);
  if sci-load-runtime-component(1, IMG, 7000, 20, 1, 0) != -1 || domain-creates != 0 || heap != allocated { return 59; }
  // The same pixel address is free for a non-display component. A plain
  // guest does not have the runtime heap reservation either.
  store64(IMG + 16, ENTRY);
  store64(leaf, COMP-PIXEL-VIRT);
  store64(IMG + 8, 1);
  if sci-load-runtime-component(1, IMG, 7000, 1, 1, 0) != 0 || domain-creates != 1 || active-frames != 0 { return 55; }
  reset();
  write-v2(1, ENTRY, SIZE, 0, 320, 1, 320);
  store64(IMG + 320, 336); store64(IMG + 328, 16);
  dyn-add(IMG + 336, COMP-HEAP-VIRT + 64, 4096, COMP-HEAP-VIRT, 128);
  if sci-load(1, IMG) != 0 || enter-user-calls != 1 { return 56; }

  // 4. sci-load (CPL3 guest path) negative cases + zero leaks
  reset();
  if sci-load(1, 0) != -1 || enter-user-calls != 0 { return 30; }
  reset();
  write-v2(1, ENTRY, SIZE, 0, 64, 0, 64);
  store64(IMG, 0xDEADBEEF);
  if sci-load(1, IMG) != -1 || enter-user-calls != 0 || active-caps() != 0 || active-comps != 0 { return 31; }
  reset();
  write-v2(0x10, ENTRY, SIZE, 0, 64, 0, 64); // undeclared cap outside SCI-GUEST-GRANTS=1
  if sci-load(1, IMG) != -1 || enter-user-calls != 0 || domain-creates != 0 || active-caps() != 0 || active-comps != 0 { return 32; }
  reset();
  write-v2(1, ENTRY, SIZE, 0, 320, 1, 320);
  store64(IMG + 320, 336); store64(IMG + 328, 16); // unresolved import
  // A packed image is refused before any lifecycle allocation.
  let before = heap;
  if runtime-instance-image-valid(IMG, SIZE) != 1 { return 48; }
  if sci-load(1, IMG) != -1 || enter-user-calls != 0 || active-caps() != 0 || active-comps != 0 || domain-creates != 0 { return 49; }
  if domain-user-owned != 0 || cap-count != 0 || active-frames != 0 || heap != before { return 50; }
  // The trusted raw-address path still unwinds after a failed bind.
  boot-size = 0;
  if sci-load(1, IMG) != -1 || enter-user-calls != 0 || active-caps() != 0 || active-comps != 0 || domain-creates != 1 { return 33; }
  if domain-user-owned != 0 || cap-count != 0 || active-frames != 0 { return 41; }

  // Only the packed guest image remains a provider after its activation ends.
  reset();
  write-v2(1, ENTRY, SIZE, 1, 304, 1, 320);
  store64(IMG + 304, 400); store64(IMG + 312, 0);
  store8(IMG + 400, 97); // export "a"
  store64(IMG + 320, 408); store64(IMG + 328, 16);
  store8(IMG + 408, 111); store8(IMG + 409, 107); // import "ok"
  let round = 0;
  while round < 2 {
    if sci-load(1, IMG) != 0 || enter-user-calls != round + 1 { return 34; }
    if domain-user-owned != 0 || active-comps != 0 || active-frames != 0 { return 35; }
    if active-caps() != 0 || cap-count != 0 || load64(cap-table-base) != 0 { return 36; }
    if round == 0 {
      if dyn-count != 2 { return 40; }
      let i = 2;
      while i < dyn-capacity { dyn-add(7000, 0x101000, 0, 0, 0); i += 1; }
      // A distinct provider cannot enter, but the original can still relaunch.
      let other = IMG + SIZE;
      i = 0;
      while i < SIZE { store8(other + i, load8(IMG + i)); i += 1; }
      store64(other + 16, ENTRY + 4096);
      if sci-load(1, other) != -1 || enter-user-calls != 1 { return 37; }
      if domain-user-owned != 0 || active-comps != 0 || active-frames != 0 || cap-count != 0 || load64(cap-table-base) != 0 { return 38; }
    }
    round += 1;
  }
  if domain-creates != 3 || dyn-count != dyn-capacity || dyn-resolve-idx(IMG + 400) != 1 { return 39; }

  // Abort after claiming the seat, then reuse the domain with a new component.
  reset();
  write-v2(1, ENTRY, SIZE, 0, SIZE, 0, SIZE);
  ps2-ring = 1;
  if sci-load-runtime-component(1, IMG, 7000, 1, 1, 0) != 134 || domain-current != 0 || active-frames != 0 { return 43; }
  if ps2-owner != 0 || sci-seat-close-hook != 0 || keyboard-closes != 1 || master != 255 || slave != 255 { return 44; }
  domain-switch(1);
  current-cap = cap-mint(5000, 1);
  if ps2-seat-open() != 0 { return 45; }
  runtime-instance-close-seat(old-owner-id);
  domain-switch(2); ps2-seat-close();
  if ps2-owner != 1 || keyboard-closes != 1 || master != 0xF9 || slave != 0xEF { return 46; }
  domain-switch(1); ps2-seat-close(); ps2-seat-close();
  if ps2-owner != 0 || sci-seat-close-hook != 0 || keyboard-closes != 2 || master != 255 || slave != 255 { return 47; }
  return 42;
}
"""

with tempfile.TemporaryDirectory(prefix="space-sci-negative-") as directory:
    path = Path(directory) / "sci_negative.in"
    path.write_text(source)
    for profile in ("default", "lean", "harden"):
        result = subprocess.run(
            [
                args.compiler, "compile", "--path", str(path),
                "--target", "jit", "--profile", profile,
                "--out", str(Path(directory) / f"out-{profile}"), "--json",
            ],
            capture_output=True, text=True, timeout=60,
        )
        try:
            report = json.loads(result.stdout)
        except json.JSONDecodeError:
            raise SystemExit(f"FAIL {profile}: compiler did not emit JSON\n{result.stdout}\n{result.stderr}")
        if not report.get("success") or report.get("eval_result") != {"Int": 42}:
            raise SystemExit(f"FAIL {profile}: eval_result={report.get('eval_result')} error={report.get('error')}")
        print(f"PASS {profile}: SCI denials, one-shot teardown and relaunch at registry capacity")
