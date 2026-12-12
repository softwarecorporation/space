"""Export 64-sample Geist masks and original hmtx advances. Only --bake needs Pillow."""
import hashlib
from pathlib import Path
import runpy
import struct
import sys
import zlib

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
EM = 64
UPEM = 1000
FACES = {
    'sans': ('Geist-Regular.ttf', '85a1c6b18a6b0a06dfe9fd4f6d6a5d4979f74ec861eaef4bc7868b5492b8a117'),
    'mono': ('GeistMono-Regular.ttf', '5a0de4b3d54ab272f76a1d8c84b7fb24c67bbec6591d5300e61c7bc10094b6c8'),
}
METRIC = struct.Struct('<HbbBB')


def bake(family, path):
    from PIL import Image, ImageFont
    metrics = runpy.run_path(str(ROOT/'scripts/pack-ttf-asset.py'))['SfntFont'](path.read_bytes())
    assert metrics.get_head()['unitsPerEm'] == UPEM
    font = ImageFont.truetype(path, EM, layout_engine=ImageFont.Layout.BASIC)
    data = bytearray()
    for cp in range(32, 127):
        gid = metrics.map_codepoint(cp)
        assert gid
        mask, (x, y) = font.getmask2(chr(cp), mode='L', anchor='ls')
        ink = Image.frombytes('L', mask.size, bytes(mask)).point(lambda p: 255 if p >= 128 else 0, '1')
        bounds = ink.getbbox()
        assert bounds or cp == 32
        l,t,r,b = bounds or (0,0,0,0)
        data.extend(METRIC.pack(metrics.get_glyph_advance(gid), x+l, -y-t, r-l, b-t))
        data.extend(ink.crop((l,t,r,b)).tobytes())
    (HERE/(family+'.z')).write_bytes(zlib.compress(data, 9))


def glyphs(family):
    data = zlib.decompress((HERE/(family+'.z')).read_bytes())
    at = 0
    for _ in range(95):
        adv,left,top,w,h = METRIC.unpack_from(data,at)
        at += METRIC.size
        stride = (w+7)//8
        rows = [data[at+i*stride:at+(i+1)*stride] for i in range(h)]
        at += stride*h
        yield adv,left,top,w,h,rows
    assert at == len(data)


def emit(family):
    data = bytearray()
    print('static const struct face_glyph %s[95]={' % family)
    for adv,left,top,w,h,rows in glyphs(family):
        print('{%d,%d,%d,%d,%d,%d},' % (len(data),adv,left,top,w,h))
        data.extend(b''.join(rows))
    assert len(data) <= 65535
    print('};\nstatic const unsigned char %s_ink[]={' % family)
    for i in range(0,len(data),32):
        print(','.join(map(str,data[i:i+32]))+',')
    print('};')


if __name__ == '__main__':
    assert sys.argv[1:] in ([], ['--bake'])
    if sys.argv[1:]:
        for family,(filename,digest) in FACES.items():
            path = ROOT/'assets/fonts'/filename
            assert hashlib.sha256(path.read_bytes()).hexdigest() == digest, filename
            bake(family,path)
    else:
        print('enum { face_em = %d, face_samples = %d };' % (UPEM, EM))
        print('struct face_glyph { unsigned short offset, advance; signed char left, top; unsigned char w,h; };')
        for family in FACES:
            emit(family)
