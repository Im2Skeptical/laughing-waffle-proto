"""Compose the browser's framed founder portraits into native images.

Ports createClassPortraitArt (vassal-class-art.js) with founder=true: the
class painting masked to the frame's opening (a circle for the Warlord, an
arch for the Philosopher), the class frame over it and the sun crest above.
The native renderer has no clip masks, so the mask is baked here.
Run: python native/tools/make-founder-portraits.py
Writes native/assets/ui/founder-warrior.png and founder-scholar.png.
"""
import pathlib

from PIL import Image, ImageDraw

ROOT = pathlib.Path(__file__).resolve().parents[2]
ART = ROOT / 'images' / 'dark-fantasy' / 'vassal-class-v1'
OUT = ROOT / 'native' / 'assets' / 'ui'
SIZE, SS = 400, 4


def quad(p0, p1, p2, steps=48):
    return [((1 - t) ** 2 * p0[0] + 2 * (1 - t) * t * p1[0] + t * t * p2[0],
             (1 - t) ** 2 * p0[1] + 2 * (1 - t) * t * p1[1] + t * t * p2[1])
            for t in (i / steps for i in range(1, steps + 1))]


def compose(class_id):
    border = Image.open(ART / f'{class_id}.png').convert('RGBA')
    painting = Image.open(ART / f'{class_id}-founder.png').convert('RGBA')
    crest = Image.open(ART / 'crest.png').convert('RGBA')
    s = SIZE
    h = s * border.height / border.width
    lift = .105 * s  # the crest rises above the frame
    canvas = Image.new('RGBA', (s, round(h + lift)), (0, 0, 0, 0))
    # Painting at (.13s, .14h), .74s x .74h, through a supersampled mask.
    big = Image.new('L', (s * SS, round(h * SS)), 0)
    draw = ImageDraw.Draw(big)
    if class_id == 'warrior':
        cx, cy, r = .5 * s * SS, .505 * h * SS, .357 * s * SS
        draw.ellipse((cx - r, cy - r, cx + r, cy + r), fill=255)
    else:
        p = lambda x, y: (x * s * SS, y * h * SS)
        path = [p(.212, .835), p(.212, .425)]
        path += quad(p(.212, .425), p(.212, .195), p(.5, .195))
        path += quad(p(.5, .195), p(.788, .195), p(.788, .425))
        path += [p(.788, .835)]
        draw.polygon(path, fill=255)
    mask = big.resize((s, round(h)), Image.LANCZOS)
    layer = Image.new('RGBA', (s, round(h)), (0, 0, 0, 0))
    layer.paste(painting.resize((round(.74 * s), round(.74 * h)), Image.LANCZOS), (round(.13 * s), round(.14 * h)))
    layer.putalpha(Image.composite(layer.getchannel('A'), Image.new('L', layer.size, 0), mask))
    canvas.alpha_composite(layer, (0, round(lift)))
    canvas.alpha_composite(border.resize((s, round(h)), Image.LANCZOS), (0, round(lift)))
    sun = crest.resize((round(.32 * s), round(.32 * s)), Image.LANCZOS)
    canvas.alpha_composite(sun, (round(.34 * s), 0))
    canvas.save(OUT / f'founder-{class_id}.png', optimize=True)


for class_id in ('warrior', 'scholar'):
    compose(class_id)
print('Founder portraits written to', OUT)
