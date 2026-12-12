"""Independent coverage oracle for the authored test controls, not guest assets."""
from pathlib import Path
import sys
import zlib


# Coordinates are relative to the loan's top left, after the Cocoa frame flip.
# The final field selects center alignment and button chrome.
release = [
    (129,22,522,17,'Spectacle would like to control your windows using accessibility features.',False),
    (129,48,522,17,'Grant access to this application in System Preferences.',False),
    (213,77,212,32,'Open System Preferences',True),
    (425,77,147,32,'Quit Spectacle',True),
]
sdk = [
    (80,76,420,24,'Review the draft before closing.',False),
    (80,125,33,11,'Wilderness walk',False),
    (390,213,150,32,'Finish review',True),
]
asset = Path(__file__).with_name('text-reference.z')


def references(is_sdk):
    masks = zlib.decompress(asset.read_bytes())
    at = 0
    for group in (release, sdk):
        for control in group:
            n = control[2] * control[3]
            if is_sdk == (group is sdk):
                yield (*control, masks[at:at+n])
            at += n
    assert at == len(masks)


def generate(font_path):
    from PIL import Image, ImageDraw, ImageFont
    font = ImageFont.truetype(font_path, 14, layout_engine=ImageFont.Layout.BASIC)
    masks = bytearray()
    for _, _, w, h, text, button in release + sdk:
        image = Image.new('L', (w, h))
        draw = ImageDraw.Draw(image)
        advances = [round(font.getlength(ch)) for ch in text]
        x = (w-sum(advances))//2 if button else 0
        ascent, descent = font.getmetrics()
        baseline = int((h-ascent-descent)/2) + ascent
        for ch, advance in zip(text, advances):
            draw.text((x, baseline), ch, fill=255, font=font, anchor='ls')
            x += advance
        masks.extend(round(v/85) for v in image.tobytes())
    asset.write_bytes(zlib.compress(masks, 9))


if __name__ == '__main__':
    generate(sys.argv[1])
