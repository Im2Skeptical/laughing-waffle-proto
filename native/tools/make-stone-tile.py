"""Bake the shared 64-pixel RELIC material from src/views/chronicle-skin.js."""

from math import cos, floor, sin
from pathlib import Path

from PIL import Image


def main():
    palette = ((255, 255, 255), (243, 244, 239), (228, 231, 223), (220, 226, 216))
    bayer = (0, 2, 3, 1)
    tile = Image.new("RGB", (64, 64))
    for y in range(tile.height):
        for x in range(tile.width):
            vein = sin(x * .25 + sin(y * .12) * 4) + cos(y * .31 + x * .03)
            shade = floor((vein + 2) * .6 + bayer[x % 2 + y % 2 * 2] * .18)
            tile.putpixel((x, y), palette[max(0, min(3, shade))])
    tile.save(Path(__file__).resolve().parents[1] / "assets/ui/stone-tile.png", optimize=True)


if __name__ == "__main__":
    main()
