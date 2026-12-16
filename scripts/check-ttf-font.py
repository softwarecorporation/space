#!/usr/bin/env python3
"""Verification suite for Space OS TrueType (.ttf) and OpenType (.otf) Font Platform.

Validates:
1. SFNT table container parser and bounds checks across TTF and OTF formats.
2. Refusal of corrupted, truncated, and invalid assets.
3. Accurate cmap Format 4 / 0 Unicode character-to-glyph mapping.
4. Horizontal metrics (hmtx/hhea) extraction and scaling.
5. TrueType quadratic Bezier curve subdivision and segment construction.
6. Fixed-point 4x supersampled scanline anti-aliasing (0..255 coverage).
7. Scalable dynamic glyph cache hits, misses, and invalidation.
8. Native compilation and execution of freestanding .in font engine.
"""
from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def resolve_in(explicit: str | None) -> str:
    if explicit and os.path.isfile(explicit) and os.access(explicit, os.X_OK):
        return explicit
    env_in = os.environ.get("IN")
    if env_in and os.path.isfile(env_in) and os.access(env_in, os.X_OK):
        return env_in
    candidates = [
        "/Users/undivisible/.codex/worktrees/compiler-loop-continuation/inauguration/in-cli/target/release/in",
        str(ROOT.parent / "inauguration/in-cli/target/release/in"),
        os.path.expanduser("~/.cargo/bin/in"),
    ]
    for c in candidates:
        if os.path.isfile(c) and os.access(c, os.X_OK):
            return c
    found = shutil.which("in")
    if found:
        return found
    raise RuntimeError("Could not locate `in` compiler binary")


def run(cmd: list[str], cwd: Path | None = None) -> tuple[int, str]:
    proc = subprocess.run(
        cmd,
        cwd=str(cwd or ROOT),
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
    )
    return proc.returncode, proc.stdout


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--in", dest="in_bin", default=None, help="Path to `in` compiler binary")
    args = parser.parse_args()

    in_compiler = resolve_in(args.in_bin)
    print(f"=== Space TrueType & OpenType Font Verification Suite ===")
    print(f"Compiler: {in_compiler}")

    # 1. Test pack-ttf-asset.py tool
    print("\n[1/4] Testing TTF/OTF asset packager & inspector...")
    pack_script = ROOT / "scripts/pack-ttf-asset.py"
    geist_font = ROOT / "assets/fonts/SpaceGeist.ttf"

    # Ensure Geist bundle exists
    if not geist_font.exists():
        rc, out = run([sys.executable, str(pack_script), "generate", "-o", str(geist_font)])
        if rc != 0:
            print(f"FAIL: could not generate SpaceGeist.ttf:\n{out}")
            return 1

    rc, out = run([sys.executable, str(pack_script), "verify", str(geist_font)])
    if rc != 0 or "glyphs=634" not in out:
        print(f"FAIL: SpaceGeist.ttf verification failed:\n{out}")
        return 1
    print("  ok: SpaceGeist.ttf verified successfully (634 glyphs)")

    space_font = ROOT / "assets/fonts/SpaceSans.ttf"
    rc, out = run([sys.executable, str(pack_script), "verify", str(space_font)])
    if rc != 0 or "glyphs=96" not in out:
        print(f"FAIL: SpaceSans.ttf verification failed:\n{out}")
        return 1
    print("  ok: SpaceSans.ttf verified successfully (96 glyphs)")

    # Check host fonts if present
    for host_font in (
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/System/Library/Fonts/Supplemental/STIXGeneral.otf",
    ):
        if os.path.exists(host_font):
            rc, out = run([sys.executable, str(pack_script), "verify", host_font])
            if rc != 0:
                print(f"FAIL: host font verification failed for {host_font}:\n{out}")
                return 1
            print(f"  ok: {os.path.basename(host_font)} verified ({'OTF' if host_font.endswith('.otf') else 'TTF'})")

    # 2. Test corrupted font rejection
    print("\n[2/4] Testing corrupted & malformed font refusal...")
    with tempfile.TemporaryDirectory(prefix="ttf-corrupt-") as tmpdir:
        tmppath = Path(tmpdir)
        # Truncated font
        (tmppath / "trunc.ttf").write_bytes(b"\x00\x01\x00\x00\x00\x04")
        rc, _ = run([sys.executable, str(pack_script), "verify", str(tmppath / "trunc.ttf")])
        if rc == 0:
            print("FAIL: accepted truncated font file")
            return 1
        print("  ok: refused truncated font")

        # Bad magic
        (tmppath / "badmagic.ttf").write_bytes(b"\xDE\xAD\xBE\xEF\x00\x01\x00\x00\x00\x00\x00\x00")
        rc, _ = run([sys.executable, str(pack_script), "verify", str(tmppath / "badmagic.ttf")])
        if rc == 0:
            print("FAIL: accepted bad magic font file")
            return 1
        print("  ok: refused bad magic font")

    # 3. Compile and execute native freestanding .in font engine tests
    print("\n[3/4] Compiling native freestanding .in TTF engine...")
    test_dir = ROOT / "build/test-ttf"
    test_dir.mkdir(parents=True, exist_ok=True)
    test_in = test_dir / "test_ttf.in"

    heap_zeros = ",".join(["0"] * 196608)
    test_code = f"""
package space.test

var heap: [Int] = [{heap_zeros}];
var heap-cursor: Int = 1024;
var fb-ready: Int = 1;
var fb-width: Int = 1920;
var fb-height: Int = 1080;
var fb-pitch: Int = 7680;
var fb-addr: Int = 0;
var fb-font-scale: Int = 2;
var comp-render-dx: Int = 0;
var comp-render-dy: Int = 0;
var comp-clip-valid: Int = 0;

fn alloc(n: Int) -> Int {{
  let p = heap-cursor;
  heap-cursor = heap-cursor + n + 64;
  return p;
}}

fn load8(p: Int) -> Int {{
  return heap[p] & 255;
}}

fn load32(p: Int) -> Int {{
  let b0 = heap[p + 0] & 255;
  let b1 = heap[p + 1] & 255;
  let b2 = heap[p + 2] & 255;
  let b3 = heap[p + 3] & 255;
  return b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
}}

fn load64(p: Int) -> Int {{
  let lo = load32(p) & 0xFFFFFFFF;
  let hi = load32(p + 4) & 0xFFFFFFFF;
  return lo | (hi << 32);
}}

fn store8(p: Int, v: Int) -> void {{
  heap[p] = v & 255;
  return;
}}

fn store32(p: Int, v: Int) -> void {{
  heap[p + 0] = v & 255;
  heap[p + 1] = (v >> 8) & 255;
  heap[p + 2] = (v >> 16) & 255;
  heap[p + 3] = (v >> 24) & 255;
  return;
}}

fn store64(p: Int, v: Int) -> void {{
  heap[p + 0] = v & 255;
  heap[p + 1] = (v >> 8) & 255;
  heap[p + 2] = (v >> 16) & 255;
  heap[p + 3] = (v >> 24) & 255;
  heap[p + 4] = (v >> 32) & 255;
  heap[p + 5] = (v >> 40) & 255;
  heap[p + 6] = (v >> 48) & 255;
  heap[p + 7] = (v >> 56) & 255;
  return;
}}

fn comp-clip-test(x: Int, y: Int) -> Int {{
  return 1;
}}

fn fb-fill-rect(x: Int, y: Int, w: Int, h: Int, c: Int) -> void {{
  return;
}}

import "../../components/text/text-utf8.in"
import "../../components/display/font-asset-spacesans.in"
import "../../components/display/font-ttf.in"

fn main() -> Int {{
  heap-cursor = 1024;

  // 1. Load the embedded Geist subset (legacy SpaceSans symbol names).
  let font-buf = space-font-spacesans-init();
  if font-buf == 0 {{ return 1; }}
  let ok = ttf-load(font-buf, SPACE-FONT-SPACESANS-SIZE);
  if ok != 1 || ttf-font-valid != 1 {{ return 2; }}

  // 2. Verify font metrics (head, maxp, hhea)
  if ttf-upem != 1000 {{ return 3; }}
  if ttf-num-glyphs != 634 {{ return 4; }}
  if ttf-ascent != 800 || ttf-descent != -200 {{ return 5; }}

  // 3. Verify cmap character mapping
  let gid-A = ttf-map-char(65);
  let gid-space = ttf-map-char(32);
  let gid-missing = ttf-map-char(0xFFFD);
  if ttf-map-char(0x20AC) == 0 || ttf-decode-glyph(ttf-map-char(233)) < 2 {{ return 20; }}
  if ttf-advance-px(65, 16) != 11 || ttf-advance-px(0x4041, 16) != 12 {{ return 21; }}
  if ttf-advance-px(0x8049, 16) != 10 || ttf-advance-px(0x8057, 16) != 10 {{ return 22; }}
  if gid-A != 34 {{ return 6; }}
  if gid-space != 1 {{ return 7; }}
  if gid-missing != 0 {{ return 8; }}

  // 4. Verify horizontal metrics (hmtx)
  let adv-A = ttf-glyph-advance(gid-A);
  let adv-space = ttf-glyph-advance(gid-space);
  if adv-A != 668 {{ return 9; }}
  if adv-space != 250 {{ return 10; }}

  // 5. Decode TrueType contours for 'A'
  let ncontours = ttf-decode-glyph(gid-A);
  if ncontours != 2 {{ return 11; }}
  let nsegs = ttf-build-segments(ncontours);
  if nsegs < 10 {{ return 12; }}

  // 6. Rasterize with 4x supersampling and verify anti-aliased coverage
  let cov = ttf-rasterize(16, 12, 16, 0, 0);
  if cov == 0 {{ return 13; }}
  // Check that coverage buffer has non-zero values
  let sum-cov = 0;
  let has-aa = 0;
  let i = 0;
  while i < 12 * 16 {{
    let v = load8(cov + i);
    sum-cov = sum-cov + v;
    if v > 0 && v < 255 {{
      has-aa = 1;
    }}
    i = i + 1;
  }}
  if sum-cov <= 0 {{ return 14; }}
  if has-aa == 0 {{ return 15; }} // Must have anti-aliased edge values (0 < v < 255)

  // 7. Dynamic glyph cache verification
  let rec1 = ttf-get-glyph(65, 16);
  if rec1 == 0 {{ return 16; }}
  let hits-before = ttf-cache-hits;
  let rec2 = ttf-get-glyph(65, 16);
  if rec2 != rec1 || ttf-cache-hits <= hits-before {{ return 17; }} // Cache hit

  // Cache invalidation
  let before = heap-cursor;
  ttf-cache-invalidate();
  let misses-before = ttf-cache-misses;
  let rec3 = ttf-get-glyph(65, 16);
  if ttf-cache-misses <= misses-before {{ return 18; }} // Cache miss after invalidate
  if heap-cursor != before {{ return 23; }}
  let ring = ttf-get-glyph(79, 32);
  let mask = load64(ring + 32);
  let stride = load64(ring);
  if mask == 0 || load8(mask + 14 * stride + stride / 2) != 0 {{ return 24; }}
  if load8(mask + 14 * stride + 2) < 128 {{ return 25; }}
  let accent = ttf-get-glyph(0xC9, 32);
  if load64(accent + 24) <= 0 || load64(accent + 32) == 0 {{ return 26; }}
  let sample = alloc(4);
  store8(sample, 65); store8(sample + 1, 0xC3); store8(sample + 2, 0xA9);
  if text-utf8-bounded(sample, 1, 1) != 65533 || text-utf8-bytes != 1 {{ return 27; }}
  if ttf-measure-string(sample, 3, 16) != ttf-draw-string-aa(-100, 0, sample, 3, 16, 0) {{ return 28; }}
  // Geist GPOS: AV -106/-114, WO -30/-48 units at 1000 units/em.
  if ttf-pair-px(65, 86, 24) != -3 || ttf-pair-px(65, 86, 12) != -1 {{ return 40; }}
  if ttf-pair-px(87, 79, 16) != 0 || ttf-pair-px(0x4057, 0x404F, 16) != -1 {{ return 41; }}
  if ttf-pair-px(65, 0x4056, 24) != 0 || ttf-pair-px(0x8041, 0x8056, 24) != 0 {{ return 43; }}
  store8(sample + 1, 86);
  let av = 11 + ttf-advance-px(86, 16) - 2;
  if ttf-measure-string(sample, 2, 16) != av || ttf-draw-string-aa(-100, 0, sample, 2, 16, 0) != av {{ return 44; }}
  // Reject the entire second glyph, including its kerning, if it won't fit.
  if ttf-run(-100, 0, sample, 2, 16, 0, 0, 1, av - 1) != 11 {{ return 45; }}
  if ttf-run(-100, 0, sample, 2, 16, 0, 0, 1, av) != av {{ return 46; }}
  if ttf-run(0, 0, sample, 2, 16, TTF-MONO, 0, 0, 19) != 10 {{ return 47; }}
  // Small UI labels: keep the cap on the shared baseline and strengthen
  // the stem without filling the gap between the uprights of H.
  if ttf-baseline(12) != 10 || ttf-baseline(24) != 19 {{ return 29; }}
  let small = ttf-get-glyph(72, 12);
  let pixels = load64(small + 32);
  let width = load64(small);
  if width != 9 || load8(pixels + 3 * width + 4) != 0 {{ return 30; }}
  if load8(pixels + 9 * width + 1) < 200 || load8(pixels + 10 * width + 1) != 0 {{ return 31; }}
  // Round each channel to nearest for both light and dark foregrounds.
  fb-addr = alloc(4);
  store32(fb-addr, 0x123456);
  store8(sample, 128);
  text-blend-mask(0, 0, 1, 1, sample, 0xFFFFFF);
  if load32(fb-addr) != 0x899AAB {{ return 32; }}
  store32(fb-addr, 0xFFFFFF);
  text-blend-mask(0, 0, 1, 1, sample, 0);
  if load32(fb-addr) != 0x7F7F7F {{ return 33; }}

  // A 16px, p 15px and comma 11px collide. Alternating A and p should
  // stay warm. Touching A last makes p the victim when comma arrives.
  ttf-cache-invalidate();
  let evictions = ttf-cache-evictions;
  let upper = ttf-get-glyph(65, 16);
  let lower = ttf-get-glyph(112, 15);
  let warm = heap-cursor;
  let hits = ttf-cache-hits;
  if ttf-get-glyph(65, 16) != upper || ttf-cache-hits != hits + 1 {{ return 34; }}
  if ttf-get-glyph(44, 11) != lower || ttf-cache-evictions != evictions + 1 {{ return 35; }}
  if ttf-get-glyph(65, 16) != upper || ttf-cache-hits != hits + 2 {{ return 36; }}
  ttf-get-glyph(112, 15);
  if ttf-cache-evictions != evictions + 2 || heap-cursor != warm {{ return 37; }}
  if load64(ttf-get-glyph(TTF-BOLD + 65, 16) + 16) != 12 {{ return 38; }}
  if load64(ttf-get-glyph(TTF-MONO + 65, 16) + 16) != 10 {{ return 39; }}

  // 8. OpenType CFF header validation test
  let cff-hdr = alloc(64);
  store32(cff-hdr + 0, 0x4F54544F); // 'OTTO'
  store8(cff-hdr + 4, 0);
  store8(cff-hdr + 5, 1);
  if ttf-load(cff-hdr, 8) != 0 {{ return 19; }} // Refuses truncated CFF

  return 42;
}}
"""
    test_in.write_text(test_code)

    print("  Compiling test_ttf.in with `in`...")
    out_bin = test_dir / "test_bin"
    rc, out = run([
        in_compiler,
        "compile",
        "--path",
        str(test_in),
        "--entry",
        "main",
        "--target",
        "jit",
        "--profile",
        "default",
        "--out",
        str(out_bin),
        "--json",
    ], cwd=test_dir)
    if rc != 0:
        print(f"FAIL: compilation failed (rc={rc}):\n{out}")
        return 1
    import json
    report = json.loads(out)
    eval_result = report.get("eval_result")
    if eval_result != {"Int": 42}:
        print(f"FAIL: unexpected eval_result: {eval_result}, report:\n{out}")
        return 1
    print("  ok: native .in TTF engine evaluated with code 42 (eval_result: 42)")

    print("\n[4/4] Summary")
    print("PASS: all TrueType & OpenType font tests green")
    return 0


if __name__ == "__main__":
    sys.exit(main())
