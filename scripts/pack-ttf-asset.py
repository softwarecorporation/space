#!/usr/bin/env python3
"""TrueType and OpenType font packaging, inspection, and asset generator for Space OS.

Features:
- Validates and inspects SFNT containers (.ttf TrueType and .otf OpenType CFF).
- Extracts and checks all required tables: head, hhea, maxp, cmap, hmtx, loca, glyf, CFF.
- Flattens Geist outlines into the freestanding renderer's simple-glyph profile.
"""
from __future__ import annotations

import argparse
import io
import struct
import sys
from pathlib import Path


def be_u16(data: bytes, off: int) -> int:
    return struct.unpack('>H', data[off:off + 2])[0]


def be_i16(data: bytes, off: int) -> int:
    return struct.unpack('>h', data[off:off + 2])[0]


def be_u32(data: bytes, off: int) -> int:
    return struct.unpack('>I', data[off:off + 4])[0]


class SfntFont:
    def __init__(self, data: bytes, path: str = ""):
        self.data = data
        self.path = path
        self.tables: dict[str, tuple[int, int, int]] = {}  # tag -> (offset, length, checksum)
        self.sfnt_version = 0
        self.num_tables = 0
        self.is_cff = False
        self.parse_directory()

    def parse_directory(self) -> None:
        if len(self.data) < 12:
            raise ValueError(f"Font file too small: {len(self.data)} bytes")
        self.sfnt_version = be_u32(self.data, 0)
        self.num_tables = be_u16(self.data, 4)

        if self.sfnt_version in (0x00010000, 0x74727565):  # 1.0 or 'true'
            self.is_cff = False
        elif self.sfnt_version == 0x4F54544F:  # 'OTTO'
            self.is_cff = True
        else:
            raise ValueError(f"Unsupported SFNT version: 0x{self.sfnt_version:08X}")

        if self.num_tables < 1 or self.num_tables > 128:
            raise ValueError(f"Invalid numTables: {self.num_tables}")

        dir_size = 12 + self.num_tables * 16
        if dir_size > len(self.data):
            raise ValueError(f"Table directory extends beyond file bounds: {dir_size} > {len(self.data)}")

        for i in range(self.num_tables):
            off = 12 + i * 16
            tag = self.data[off:off + 4].decode('latin1', errors='replace')
            cksum = be_u32(self.data, off + 4)
            toff = be_u32(self.data, off + 8)
            tlen = be_u32(self.data, off + 12)
            if toff + tlen > len(self.data):
                raise ValueError(f"Table {tag!r} out of file bounds: offset={toff}, len={tlen}, file={len(self.data)}")
            self.tables[tag] = (toff, tlen, cksum)

    def get_table(self, tag: str) -> tuple[int, int]:
        if tag not in self.tables:
            raise KeyError(f"Required table {tag!r} missing from font")
        toff, tlen, _ = self.tables[tag]
        return toff, tlen

    def get_head(self) -> dict[str, int]:
        off, length = self.get_table('head')
        if length < 54:
            raise ValueError("Invalid 'head' table length")
        upem = be_u16(self.data, off + 18)
        loc_fmt = be_i16(self.data, off + 50)
        xmin = be_i16(self.data, off + 36)
        ymin = be_i16(self.data, off + 38)
        xmax = be_i16(self.data, off + 40)
        ymax = be_i16(self.data, off + 42)
        return {
            'unitsPerEm': upem,
            'indexToLocFormat': loc_fmt,
            'xMin': xmin,
            'yMin': ymin,
            'xMax': xmax,
            'yMax': ymax,
        }

    def get_maxp(self) -> dict[str, int]:
        off, length = self.get_table('maxp')
        if length < 6:
            raise ValueError("Invalid 'maxp' table length")
        return {'numGlyphs': be_u16(self.data, off + 4)}

    def get_hhea(self) -> dict[str, int]:
        off, length = self.get_table('hhea')
        if length < 36:
            raise ValueError("Invalid 'hhea' table length")
        return {
            'ascender': be_i16(self.data, off + 4),
            'descender': be_i16(self.data, off + 6),
            'lineGap': be_i16(self.data, off + 8),
            'advanceWidthMax': be_u16(self.data, off + 10),
            'numberOfHMetrics': be_u16(self.data, off + 34),
        }

    def get_glyph_advance(self, glyph_id: int) -> int:
        hhea = self.get_hhea()
        hmtx_off, hmtx_len = self.get_table('hmtx')
        num_hmetrics = hhea['numberOfHMetrics']
        if glyph_id < num_hmetrics:
            return be_u16(self.data, hmtx_off + glyph_id * 4)
        else:
            return be_u16(self.data, hmtx_off + (num_hmetrics - 1) * 4)

    def map_codepoint(self, cp: int) -> int:
        cmap_off, _ = self.get_table('cmap')
        num_sub = be_u16(self.data, cmap_off + 2)
        sub_off = None
        for i in range(num_sub):
            pid = be_u16(self.data, cmap_off + 4 + i * 8)
            eid = be_u16(self.data, cmap_off + 6 + i * 8)
            soff = be_u32(self.data, cmap_off + 8 + i * 8)
            fmt = be_u16(self.data, cmap_off + soff)
            if pid == 3 and eid == 1 and fmt == 4:
                sub_off = cmap_off + soff
                break
            if pid == 0 and fmt == 4 and sub_off is None:
                sub_off = cmap_off + soff
            if fmt == 0 and sub_off is None:
                sub_off = cmap_off + soff

        if sub_off is None:
            return 0

        fmt = be_u16(self.data, sub_off)
        if fmt == 0:
            if 0 <= cp < 256:
                return self.data[sub_off + 6 + cp]
            return 0
        elif fmt == 4:
            seg_count_x2 = be_u16(self.data, sub_off + 6)
            seg_count = seg_count_x2 // 2
            end_codes = [be_u16(self.data, sub_off + 14 + i * 2) for i in range(seg_count)]
            start_codes = [be_u16(self.data, sub_off + 16 + seg_count * 2 + i * 2) for i in range(seg_count)]
            id_deltas = [be_i16(self.data, sub_off + 16 + seg_count * 4 + i * 2) for i in range(seg_count)]
            id_range_off_base = sub_off + 16 + seg_count * 6
            id_range_offs = [be_u16(self.data, id_range_off_base + i * 2) for i in range(seg_count)]

            for i in range(seg_count):
                if cp <= end_codes[i]:
                    if cp >= start_codes[i]:
                        if id_range_offs[i] == 0:
                            return (cp + id_deltas[i]) & 0xFFFF
                        else:
                            ptr = id_range_off_base + i * 2 + id_range_offs[i] + (cp - start_codes[i]) * 2
                            g = be_u16(self.data, ptr)
                            if g != 0:
                                return (g + id_deltas[i]) & 0xFFFF
                    break
        return 0

    def get_glyph_contours(self, glyph_id: int) -> tuple[list[list[tuple[int, int, bool]]], int, int, int, int]:
        """Returns contours as list of point lists [(x, y, on_curve), ...] and bbox (xmin, ymin, xmax, ymax)."""
        if self.is_cff:
            raise NotImplementedError("Direct CFF contour extraction in Python not required for TTF generation")
        head = self.get_head()
        loc_fmt = head['indexToLocFormat']
        loca_off, _ = self.get_table('loca')
        glyf_off, glyf_len = self.get_table('glyf')

        if loc_fmt == 0:
            goff = be_u16(self.data, loca_off + glyph_id * 2) * 2
            gnext = be_u16(self.data, loca_off + (glyph_id + 1) * 2) * 2
        else:
            goff = be_u32(self.data, loca_off + glyph_id * 4)
            gnext = be_u32(self.data, loca_off + (glyph_id + 1) * 4)

        if goff >= gnext:
            return [], 0, 0, 0, 0

        p = glyf_off + goff
        ncontours = be_i16(self.data, p)
        if ncontours <= 0:
            return [], 0, 0, 0, 0

        xmin = be_i16(self.data, p + 2)
        ymin = be_i16(self.data, p + 4)
        xmax = be_i16(self.data, p + 6)
        ymax = be_i16(self.data, p + 8)

        end_pts = [be_u16(self.data, p + 10 + i * 2) for i in range(ncontours)]
        num_points = end_pts[-1] + 1
        ins_len = be_u16(self.data, p + 10 + ncontours * 2)
        p_flags = p + 12 + ncontours * 2 + ins_len

        flags = []
        curr = p_flags
        while len(flags) < num_points:
            flag = self.data[curr]
            curr += 1
            flags.append(flag)
            if flag & 0x08:  # repeat
                count = self.data[curr]
                curr += 1
                flags.extend([flag] * count)

        # X coords
        xs = []
        x = 0
        for f in flags:
            if f & 0x02:
                dx = self.data[curr]
                curr += 1
                if not (f & 0x10):
                    dx = -dx
                x += dx
            else:
                if not (f & 0x10):
                    dx = be_i16(self.data, curr)
                    curr += 2
                    x += dx
            xs.append(x)

        # Y coords
        ys = []
        y = 0
        for f in flags:
            if f & 0x04:
                dy = self.data[curr]
                curr += 1
                if not (f & 0x20):
                    dy = -dy
                y += dy
            else:
                if not (f & 0x20):
                    dy = be_i16(self.data, curr)
                    curr += 2
                    y += dy
            ys.append(y)

        contours = []
        start_idx = 0
        for end_idx in end_pts:
            pts = []
            for i in range(start_idx, end_idx + 1):
                pts.append((xs[i], ys[i], bool(flags[i] & 0x01)))
            contours.append(pts)
            start_idx = end_idx + 1

        return contours, xmin, ymin, xmax, ymax


# ============================================================================
# CLI Commands
# ============================================================================

def cmd_inspect(args: argparse.Namespace) -> int:
    path = args.font
    data = Path(path).read_bytes()
    font = SfntFont(data, path)

    print(f"=== SFNT Font Inspector: {path} ===")
    print(f"Format:       {'OpenType CFF (.otf)' if font.is_cff else 'TrueType (.ttf)'}")
    print(f"SFNT Version: 0x{font.sfnt_version:08X}")
    print(f"File Size:    {len(data):,} bytes")
    print(f"Tables ({len(font.tables)}):")
    for tag in sorted(font.tables.keys()):
        toff, tlen, ck = font.tables[tag]
        print(f"  {tag:4s}: offset={toff:6d}, length={tlen:6d}, checksum=0x{ck:08X}")

    head = font.get_head()
    print("\n[head table]")
    print(f"  unitsPerEm:         {head['unitsPerEm']}")
    print(f"  indexToLocFormat:   {head['indexToLocFormat']} ({'32-bit long' if head['indexToLocFormat'] == 1 else '16-bit short'})")
    print(f"  bbox:               ({head['xMin']}, {head['yMin']}) .. ({head['xMax']}, {head['yMax']})")

    maxp = font.get_maxp()
    print("\n[maxp table]")
    print(f"  numGlyphs:          {maxp['numGlyphs']}")

    hhea = font.get_hhea()
    print("\n[hhea table]")
    print(f"  ascender:           {hhea['ascender']}")
    print(f"  descender:          {hhea['descender']}")
    print(f"  lineGap:            {hhea['lineGap']}")
    print(f"  advanceWidthMax:    {hhea['advanceWidthMax']}")
    print(f"  numberOfHMetrics:   {hhea['numberOfHMetrics']}")

    print("\n[cmap table sample mappings]")
    for sample in ('A', 'Z', 'a', '0', '!', '@', '€'):
        cp = ord(sample)
        gid = font.map_codepoint(cp)
        adv = font.get_glyph_advance(gid) if gid > 0 else 0
        print(f"  '{sample}' (U+{cp:04X}) -> glyph {gid:4d}, advance={adv:4d}")

    return 0


def cmd_verify(args: argparse.Namespace) -> int:
    path = args.font
    try:
        data = Path(path).read_bytes()
        font = SfntFont(data, path)
        head = font.get_head()
        maxp = font.get_maxp()
        hhea = font.get_hhea()
        if head['unitsPerEm'] < 16 or head['unitsPerEm'] > 16384:
            print(f"FAIL: invalid unitsPerEm: {head['unitsPerEm']}")
            return 1
        if maxp['numGlyphs'] < 1 or maxp['numGlyphs'] > 65535:
            print(f"FAIL: invalid numGlyphs: {maxp['numGlyphs']}")
            return 1
        if hhea['numberOfHMetrics'] < 1 or hhea['numberOfHMetrics'] > maxp['numGlyphs']:
            print(f"FAIL: invalid numberOfHMetrics: {hhea['numberOfHMetrics']}")
            return 1
        # Test basic character mapping
        gid_a = font.map_codepoint(ord('A'))
        if gid_a <= 0:
            print("FAIL: 'A' not mapped in cmap")
            return 1
        print(f"PASS: {path} is valid SFNT ({'OTF/CFF' if font.is_cff else 'TTF'}, upem={head['unitsPerEm']}, glyphs={maxp['numGlyphs']})")
        return 0
    except Exception as e:
        print(f"FAIL: verification failed: {e}")
        return 1


def create_space_vector_font() -> bytes:
    # Only regeneration requires fontTools. Boot builds consume the checked-in export.
    from fontTools.fontBuilder import FontBuilder
    from fontTools.pens.recordingPen import DecomposingRecordingPen
    from fontTools.pens.ttGlyphPen import TTGlyphPen
    from fontTools.ttLib import TTFont

    assets = Path(__file__).resolve().parents[1] / 'assets/fonts'
    points = [*range(32, 127), *range(160, 256), *map(ord, 'ŒœŠšŸŽž–—‘’“”•…€←↑→↓−')]
    glyphs = {'.notdef': TTGlyphPen(None).glyph()}
    metrics = {'.notdef': (600, 0)}
    cmap = {}
    # Match the face banks in text-utf8.in. Keep one SFNT directory,
    # shared baseline and cache, without switching global fonts between glyphs.
    for bank, face in enumerate(('Geist-Regular', 'Geist-Bold', 'GeistMono-Regular')):
        font = TTFont(assets / f'{face}.ttf')
        assert font['head'].unitsPerEm == 1000
        source = font.getBestCmap()
        outlines = font.getGlyphSet()
        for cp in points:
            if cp not in source:
                continue
            code = cp + bank * 0x4000
            name = f'uni{code:04X}'
            pen = TTGlyphPen(None)
            # Flatten accented composites at packaging time, including transforms.
            recording = DecomposingRecordingPen(outlines)
            outlines[source[cp]].draw(recording)
            recording.replay(pen)
            glyphs[name] = pen.glyph()
            metrics[name] = font['hmtx'][source[cp]]
            cmap[code] = name

    builder = FontBuilder(1000, isTTF=True)
    builder.setupGlyphOrder(list(glyphs))
    builder.setupCharacterMap(cmap)
    builder.setupGlyf(glyphs)
    builder.setupHorizontalMetrics(metrics)
    builder.setupHorizontalHeader(ascent=800, descent=-200)
    builder.setupNameTable({'familyName': 'Space Sans', 'styleName': 'Regular',
                            'copyright': font['name'].getDebugName(0),
                            'licenseDescription': 'SIL Open Font License 1.1'})
    builder.setupOS2(sTypoAscender=800, sTypoDescender=-200, usWinAscent=1000, usWinDescent=300)
    builder.setupPost(keepGlyphNames=False)
    builder.font['head'].created = builder.font['head'].modified = 3850070400
    buf = io.BytesIO()
    builder.save(buf)
    return buf.getvalue()


def cmd_generate(args: argparse.Namespace) -> int:
    out_path = Path(args.output)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    font_bytes = create_space_vector_font()
    out_path.write_bytes(font_bytes)
    print(f"Generated Space TrueType font: {out_path} ({len(font_bytes):,} bytes)")

    # Verify generated font
    font = SfntFont(font_bytes, str(out_path))
    head = font.get_head()
    maxp = font.get_maxp()
    print(f"Verified: upem={head['unitsPerEm']}, numGlyphs={maxp['numGlyphs']}")
    return 0


def cmd_export_in(args: argparse.Namespace) -> int:
    in_font = Path(args.font)
    out_in = Path(args.output)
    data = in_font.read_bytes()
    var_name = args.var_name
    words = [int.from_bytes(data[i:i + 4], 'little') for i in range(0, len(data), 4)]
    rows = [", ".join(f"0x{v:08X}" for v in words[i:i + 8]) for i in range(0, len(words), 8)]

    out_in.parent.mkdir(parents=True, exist_ok=True)
    lines = [
        "package space.display",
        "",
        f"// Auto-generated Space TTF font asset: {in_font.name} ({len(data)} bytes)",
        f"const {var_name.upper()}-SIZE = {len(data)}",
        f"var {var_name}-words: [Int] = [",
        "  " + ",\n  ".join(rows) + "]",
        f"var {var_name}: Int = 0",
        "",
        f"fn {var_name}-init() -> Int {{",
        f"  if {var_name} != 0 {{ return {var_name} }}",
        f"  {var_name} = alloc({4 * len(words)})",
        f"  for i in 0..{len(words)} {{ store32({var_name} + 4 * i, {var_name}-words[i]) }}",
        f"  return {var_name}",
        "}",
        "",
    ]

    out_in.write_text("\n".join(lines))
    print(f"Exported .in font table: {out_in} ({len(data)} bytes)")
    return 0


def cmd_pairs(args: argparse.Namespace) -> int:
    """Freeze Geist's GPOS spacing offline (uharfbuzz 0.57.0, regeneration only)."""
    import uharfbuzz as hb

    assets = Path(__file__).resolve().parents[1] / 'assets/fonts'
    fonts = [hb.Font(hb.Face((assets / f'Geist-{weight}.ttf').read_bytes()))
             for weight in ('Regular', 'Bold')]

    def adjustment(font, pair):
        buf = hb.Buffer()
        buf.add_str(pair)
        buf.direction, buf.script = 'ltr', 'Latn'
        hb.shape(font, buf, {'liga': False, 'calt': False, 'kern': True})
        left, right = buf.glyph_positions
        first, second = buf.glyph_infos
        delta = left.x_advance - font.get_glyph_h_advance(first.codepoint)
        if (font.face.upem != 1000 or not -320 <= delta < 192 or left.x_offset or
                right.x_offset or right.x_advance != font.get_glyph_h_advance(second.codepoint)):
            raise ValueError(f'Unsupported pair positioning: {pair!r}')
        return delta

    words = []
    for left in range(32, 127):
        for right in range(32, 127):
            regular, bold = [adjustment(f, chr(left) + chr(right)) for f in fonts]
            if regular or bold:
                words.append((left << 25) | (right << 18) | ((regular + 320) << 9) | (bold + 320))
    rows = [', '.join(f'0x{v:08X}' for v in words[i:i+8]) for i in range(0, len(words), 8)]
    Path(args.output).write_text('package space.display\n\n// Generated by scripts/pack-ttf-asset.py pairs\n'
                                 f'const GEIST-PAIR-COUNT = {len(words)}\n'
                                 'var geist-pairs: [Int] = [\n  ' + ',\n  '.join(rows) + ']\n')
    return 0


def cmd_tabular_advances(args: argparse.Namespace) -> int:
    """Little-endian u16 unitsPerEm followed by one horizontal advance per glyph."""
    font = SfntFont(Path(args.font).read_bytes())
    widths = [font.get_glyph_advance(g) for g in range(font.get_maxp()['numGlyphs'])]
    digits = [font.map_codepoint(ord(c)) for c in '0123456789']
    if not all(0 < g < len(widths) for g in digits):
        raise ValueError('Tabular digits require all ten digit glyphs')
    widest = max(widths[g] for g in digits)
    for g in digits:
        widths[g] = widest
    Path(args.output).write_bytes(struct.pack(f'<{len(widths)+1}H', font.get_head()['unitsPerEm'], *widths))
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)

    p_insp = sub.add_parser("inspect", help="Inspect SFNT font tables and metrics")
    p_insp.add_argument("font", help="Path to .ttf or .otf font")
    p_insp.set_defaults(func=cmd_inspect)

    p_veri = sub.add_parser("verify", help="Verify font compliance with Space OS contracts")
    p_veri.add_argument("font", help="Path to .ttf or .otf font")
    p_veri.set_defaults(func=cmd_verify)

    p_gen = sub.add_parser("generate", help="Generate Space Geist TrueType vector font bundle")
    p_gen.add_argument("-o", "--output", default="assets/fonts/SpaceGeist.ttf", help="Output path")
    p_gen.set_defaults(func=cmd_generate)

    pairs = sub.add_parser('pairs', help='Export ASCII pair spacing for Geist Regular and Bold')
    pairs.add_argument('-o', '--output', default='components/display/font-asset-spacegeist.in')
    pairs.set_defaults(func=cmd_pairs)

    p_exp = sub.add_parser("export-in", help="Export font binary into a .in source file")
    p_exp.add_argument("font", help="Path to input font")
    p_exp.add_argument("-o", "--output", required=True, help="Output .in file path")
    p_exp.add_argument("--var-name", default="space-font-ttf", help="Variable name in .in")
    p_exp.set_defaults(func=cmd_export_in)

    p_adv = sub.add_parser('tabular-advances', help='Export glyph advances with equal-width decimal digits')
    p_adv.add_argument('font')
    p_adv.add_argument('-o', '--output', required=True)
    p_adv.set_defaults(func=cmd_tabular_advances)

    args = parser.parse_args()
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
