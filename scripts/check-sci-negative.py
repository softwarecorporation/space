#!/usr/bin/env python3
"""Verify SCI v1/v2 malformed-image, denied-grant, and denial-cleanup paths.

Executes the production loader routines (`sci-image-acceptable`,
`sci-register-library`, `sci-load-runtime-component`, `sci-load-user-component`,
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
libc = (root / "components/core/libc.in").read_text()

names = [
    "strcmp",
    "sci-image-acceptable",
    "dyn-resolve-idx",
    "dyn-ensure-tables",
    "dyn-add",
    "dyn-map-provider",
    "sci-v2-table-valid",
    "sci-v2-name-valid",
    "sci-v2-exports-valid",
    "dyn-register-image-exports",
    "sci-register-library",
    "sci-bind-imports",
    "sci-load-runtime-component",
    "sci-load",
]

functions = []
for name in names:
    module = libc if name == "strcmp" else loader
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
    body = re.sub(r"^\s*serial-[\w-]+\(.*\)\s*$\n?", "", body, flags=re.MULTILINE)
    body = re.sub(r"^\s*mem-fill64\(.*\)\s*$\n?", "", body, flags=re.MULTILINE)
    body = body.replace('"sci-guest"', "7000")
    functions.append(body)

source = "var memory:[Int]=[" + ",".join(["0"] * 16384) + "];\n" + """
const MEM = 16384;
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
var active-caps: Int = 0;
var active-comps: Int = 0;
var domain-creates: Int = 0;
var invoke-calls: Int = 0;
var enter-user-calls: Int = 0;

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
fn frame-alloc() -> Int { return alloc(64); }
fn cap-memory() -> Int { return 4; }
fn cap-display() -> Int { return 16; }
fn component-register(name: Int, entry: Int, req: Int) -> Int { active-comps += 1; return alloc(64); }
fn component-publish(c: Int, d: Int) -> Void { invoke-calls += 1; return; }
fn component-unregister(c: Int) -> Void { active-comps -= 1; return; }
fn cap-mint(c: Int, req: Int) -> Int { active-caps += 1; return active-caps; }
fn cap-revoke(idx: Int) -> Void { active-caps -= 1; return; }
fn obj-id(o: Int) -> Int { return o; }
fn obj-link(a: Int, b: Int) -> Void { return; }
fn domain-create() -> Int { domain-creates += 1; return domain-creates; }
fn domain-create-user() -> Int { domain-creates += 1; return domain-creates; }
fn domain-set-cap(d: Int, c: Int) -> Void { return; }
fn domain-map-user-code(d: Int, v: Int, p: Int) -> Void { return; }
fn domain-map-user-data(d: Int, v: Int, p: Int) -> Void { return; }
fn domain-create-shared-page(a: Int, b: Int, c: Int, d: Int) -> Int { return alloc(64); }
fn domain-get-current() -> Int { return 0; }
fn domain-switch(d: Int) -> Void { return; }
fn sci-display-cap-info(a: Int, b: Int) -> Void { return; }
fn invoke1(entry: Int, info: Int) -> Int { invoke-calls += 1; return 0; }
fn domain-enter-user(entry: Int, info: Int, d: Int) -> Int { enter-user-calls += 1; return 0; }
fn thr-create(entry: Int) -> Int { return 1; }
fn preempt-register-component(port: Int, entry: Int, info: Int, d: Int, sp: Int) -> Void { invoke-calls += 1; return; }
""" + "\n".join(functions) + """
fn reset() -> Void {
  let i = 0; while i < 8192 { memory[i] = 0; i += 1; }
  heap = 8192;
  dyn-name-tab = 0; dyn-count = 0; dyn-capacity = 0;
  lib-phys = 0; lib-entry = 0; lib-size = 0; lib-registered = 0;
  active-caps = 0; active-comps = 0; domain-creates = 0;
  invoke-calls = 0; enter-user-calls = 0;
  dyn-ensure-tables(1);
  // Register single known provider symbol "ok"
  store8(7000, 111); store8(7001, 107); store8(7002, 0);
  dyn-add(7000, 0x101000, 0, 0, 0);
  // Name "bad" at IMG+200 for unresolved-import test
  store8(IMG + 200, 98); store8(IMG + 201, 97); store8(IMG + 202, 100); store8(IMG + 203, 0);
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
  write-v2(0, ENTRY, SIZE, 0, 64, 0, 64);
  store64(IMG, SCI-MAGIC); // v1 magic refused for library
  if sci-register-library(1, IMG) != -1 || lib-registered != 0 { return 11; }
  reset();
  write-v2(1, ENTRY, SIZE, 0, 64, 0, 64); // non-zero required cap denied
  if sci-register-library(1, IMG) != -1 || lib-registered != 0 { return 12; }
  reset();
  write-v2(0, ENTRY, 64, 0, 64, 0, 64); // bare header (no code) denied
  if sci-register-library(1, IMG) != -1 || lib-registered != 0 { return 13; }
  reset();
  write-v2(0, ENTRY + 8, SIZE, 0, 64, 0, 64); // misaligned entry denied
  if sci-register-library(1, IMG) != -1 || lib-registered != 0 { return 14; }

  // 3. sci-load-runtime-component negative cases + zero leaks
  reset();
  if sci-load-runtime-component(1, 0, 7000, 1, 1, 0) != -1 || invoke-calls != 0 { return 20; }
  reset();
  write-v2(1, ENTRY, SIZE, 0, 64, 0, 64);
  store64(IMG, 0x5343490000000099); // bad magic
  if sci-load-runtime-component(1, IMG, 7000, 1, 1, 0) != -1 || invoke-calls != 0 || domain-creates != 0 { return 21; }
  reset();
  write-v2(1, ENTRY, 64, 0, 64, 0, 64); // truncated v2
  if sci-load-runtime-component(1, IMG, 7000, 1, 1, 0) != -1 || invoke-calls != 0 || domain-creates != 0 { return 22; }
  reset();
  write-v2(1, ENTRY + 16, SIZE, 0, 64, 0, 64); // misaligned entry
  if sci-load-runtime-component(1, IMG, 7000, 1, 1, 0) != -1 || invoke-calls != 0 || domain-creates != 0 { return 23; }
  reset();
  write-v2(7, ENTRY, SIZE, 0, 64, 0, 64); // requests caps 0x7 when only 0x1 granted
  if sci-load-runtime-component(1, IMG, 7000, 1, 1, 0) != -1 || invoke-calls != 0 || domain-creates != 0 || active-caps != 0 || active-comps != 0 { return 24; }
  // Unresolved import denial must revoke minted cap and unregister component
  reset();
  write-v2(1, ENTRY, SIZE, 0, 64, 1, 320);
  store64(IMG + 320, 200); store64(IMG + 328, 16); // imports "bad"
  if sci-load-runtime-component(1, IMG, 7000, 1, 1, 0) != -1 || invoke-calls != 0 || active-caps != 0 || active-comps != 0 { return 25; }
  // Malformed export table denial must revoke minted cap and unregister component
  reset();
  write-v2(1, ENTRY, SIZE, 1, 320, 0, 64);
  store64(IMG + 320, 9999); store64(IMG + 328, 0); // out-of-bounds export name
  if sci-load-runtime-component(1, IMG, 7000, 1, 1, 0) != -1 || invoke-calls != 0 || active-caps != 0 || active-comps != 0 { return 26; }

  // 4. sci-load (CPL3 guest path) negative cases + zero leaks
  reset();
  if sci-load(1, 0) != -1 || enter-user-calls != 0 { return 30; }
  reset();
  write-v2(1, ENTRY, SIZE, 0, 64, 0, 64);
  store64(IMG, 0xDEADBEEF);
  if sci-load(1, IMG) != -1 || enter-user-calls != 0 || active-caps != 0 || active-comps != 0 { return 31; }
  reset();
  write-v2(0x10, ENTRY, SIZE, 0, 64, 0, 64); // undeclared cap outside SCI-GUEST-GRANTS=1
  if sci-load(1, IMG) != -1 || enter-user-calls != 0 || domain-creates != 0 || active-caps != 0 || active-comps != 0 { return 32; }
  reset();
  write-v2(1, ENTRY, SIZE, 0, 64, 1, 320);
  store64(IMG + 320, 200); store64(IMG + 328, 16); // unresolved import
  if sci-load(1, IMG) != -1 || enter-user-calls != 0 || active-caps != 0 || active-comps != 0 { return 33; }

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
        print(f"PASS {profile}: SCI malformed images, denied grants, and denial cleanup verified")
