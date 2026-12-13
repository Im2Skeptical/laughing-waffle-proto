"""Rasterize the browser's code-drawn card symbols into one native sheet.

Ports addResourceIcon (resource-cost-pixi.js), eventIcon and the winter
season mark (piece-face-chrome.js). Geometry is the browser's 32-unit grid.
Run: python native/tools/make-face-icons.py
Writes native/assets/ui/face-icons.png (8 columns of 64 px cells).
"""
import math
import pathlib

from PIL import Image, ImageDraw

CELL, SS = 64, 8
K = CELL * SS / 32  # supersampled pixels per browser unit
GOLD, PALE = '#e7ca8c', '#e3cc94'

ICONS = ['freeAllegiance', 'crown', 'monster', 'chaos', 'population', 'hourglass', 'trade', 'knowledge',
         'research', 'housingCapacity', 'foodCapacity', 'activation', 'defense', 'support', 'danger',
         'campaign', 'challenge', 'development', 'winter']


def pts(values):
    return [(values[i] * K, values[i + 1] * K) for i in range(0, len(values), 2)]


def poly(draw, values, fill=None, line=GOLD, width=2.0):
    points = pts(values)
    if fill:
        draw.polygon(points, fill=fill)
    if line:
        draw.line(points + [points[0]], fill=line, width=round(width * K), joint='curve')


def path(draw, values, line=GOLD, width=2.0):
    draw.line(pts(values), fill=line, width=round(width * K), joint='curve')


def circle(draw, x, y, r, fill=None, line=None, width=2.0):
    box = [(x - r) * K, (y - r) * K, (x + r) * K, (y + r) * K]
    draw.ellipse(box, fill=fill, outline=line, width=round(width * K) if line else 0)


def rounded(draw, x, y, w, h, r, fill=None, line=GOLD, width=2.0):
    draw.rounded_rectangle([x * K, y * K, (x + w) * K, (y + h) * K], radius=r * K, fill=fill,
                           outline=line, width=round(width * K) if line else 0)


def shield(draw):
    poly(draw, [5, 5, 16, 2, 27, 5, 25, 21, 16, 30, 7, 21], fill='#293b39', line=PALE, width=1.5)


def paint(draw, name):
    if name == 'freeAllegiance':
        path(draw, [7, 30, 7, 3], line='#92c8c0')
        poly(draw, [8, 3, 27, 3, 23, 10, 27, 17, 8, 17], fill='#477f78', line='#92c8c0')
    elif name == 'crown':
        poly(draw, [3, 8, 10, 15, 16, 3, 22, 15, 29, 8, 26, 25, 6, 25], fill='#c58b68')
        rounded(draw, 6, 26, 20, 4, 1, fill='#f2d5a4')
        for x, y in [(3, 7), (16, 3), (29, 7)]:
            circle(draw, x, y, 2, fill='#f2d5a4', line=GOLD)
    elif name == 'monster':
        poly(draw, [4, 2, 12, 8, 20, 8, 28, 2, 26, 22, 16, 30, 6, 22], fill='#8f4b42')
        circle(draw, 11, 15, 2, fill='#ffddbc')
        circle(draw, 21, 15, 2, fill='#ffddbc')
    elif name == 'chaos':
        poly(draw, [16, 1, 20, 9, 28, 5, 24, 14, 31, 19, 22, 21, 22, 30, 15, 25, 7, 31, 8, 22, 1, 17, 10, 13, 7, 4],
             fill='#293b39')
        circle(draw, 16, 17, 5, fill='#ad7759', line=GOLD)
    elif name == 'population':
        for x, y, r in [(16, 7, 4), (5, 11, 3), (27, 11, 3)]:
            circle(draw, x, y, r, fill=GOLD, line=GOLD)
        for box in [(10, 14, 12, 15, 4), (1, 17, 6, 11, 3), (25, 17, 6, 11, 3)]:
            rounded(draw, *box)
    elif name == 'hourglass':
        path(draw, [7, 3, 25, 3])
        path(draw, [7, 29, 25, 29])
        path(draw, [9, 4, 9, 10, 22, 22, 22, 28])
        path(draw, [23, 4, 23, 10, 10, 22, 10, 28])
        poly(draw, [11, 25, 21, 25, 16, 19], fill='#e7ca8cb3', line=None)
    elif name == 'trade':
        path(draw, [4, 10, 27, 10, 22, 5])
        path(draw, [27, 10, 22, 15])
        path(draw, [28, 23, 5, 23, 10, 18])
        path(draw, [5, 23, 10, 28])
    elif name in ('knowledge', 'research'):
        poly(draw, [3, 6, 15, 9, 15, 28, 3, 25], fill='#617e87cc')
        poly(draw, [17, 9, 29, 6, 29, 25, 17, 28], fill='#617e87cc')
        if name == 'research':
            path(draw, [11, 3, 21, 3])
            path(draw, [16, 1, 16, 6])
    elif name == 'housingCapacity':
        path(draw, [2, 16, 16, 4, 30, 16])
        path(draw, [7, 13, 7, 28, 25, 28, 25, 13])
    elif name == 'foodCapacity':
        rounded(draw, 6, 7, 20, 21, 3)
        path(draw, [6, 13, 26, 13])
        path(draw, [12, 3, 20, 3])
    elif name == 'activation':
        poly(draw, [16, 1, 20, 12, 30, 16, 20, 20, 16, 31, 12, 20, 2, 16, 12, 12], fill='#f7df92')
    elif name == 'development':
        poly(draw, [16, 2, 20, 12, 30, 16, 20, 20, 16, 30, 12, 20, 2, 16, 12, 12], fill='#293b39', line=PALE, width=1.5)
    elif name == 'danger':
        poly(draw, [16, 3, 30, 28, 2, 28], fill='#293b39', line=PALE, width=1.5)
        path(draw, [16, 12, 16, 20], line='#f5e2ad', width=3)
        circle(draw, 16, 24, 1.6, fill='#f5e2ad')
    elif name in ('defense', 'support', 'campaign', 'challenge'):
        shield(draw)
        if name == 'support':
            path(draw, [10, 15, 22, 15], line=PALE, width=1.5)
            path(draw, [16, 9, 16, 22], line=PALE, width=1.5)
        elif name == 'defense':
            path(draw, [16, 6, 16, 26], line=PALE, width=1.5)
        else:
            path(draw, [9, 9, 23, 23], line=PALE, width=1.5)
            path(draw, [23, 9, 9, 23], line=PALE, width=1.5)
            if name == 'campaign':
                circle(draw, 16, 16, 4, line=PALE, width=1.5)
    elif name == 'winter':
        r = 32 * .4
        for i in range(6):
            a = i * math.pi / 3
            c, s = math.cos(a), math.sin(a)
            path(draw, [16, 16, 16 + c * r, 16 + s * r], line='#c2d9da', width=1.5)
            for sign in (-1, 1):
                path(draw, [16 + c * r * .6, 16 + s * r * .6,
                            16 + c * r * .4 - s * r * .22 * sign, 16 + s * r * .4 + c * r * .22 * sign],
                     line='#c2d9da', width=1.5)


def main():
    columns = 8
    rows = math.ceil(len(ICONS) / columns)
    sheet = Image.new('RGBA', (columns * CELL, rows * CELL), (0, 0, 0, 0))
    for index, name in enumerate(ICONS):
        big = Image.new('RGBA', (CELL * SS, CELL * SS), (0, 0, 0, 0))
        paint(ImageDraw.Draw(big, 'RGBA'), name)
        sheet.paste(big.resize((CELL, CELL), Image.LANCZOS), (index % columns * CELL, index // columns * CELL))
    out = pathlib.Path(__file__).resolve().parents[1] / 'assets' / 'ui' / 'face-icons.png'
    sheet.save(out, optimize=True)
    print(out, sheet.size)
    for index, name in enumerate(ICONS):
        print(f'    face-{name}: {index % columns * CELL}px {index // columns * CELL}px {CELL}px {CELL}px;')


if __name__ == '__main__':
    main()
