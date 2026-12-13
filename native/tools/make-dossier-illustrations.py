"""Crop and fade the four browser founder ability illustrations for native.

Run from the repo root: python native/tools/make-dossier-illustrations.py
"""

from pathlib import Path

from PIL import Image, ImageDraw, ImageOps

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "images" / "dark-fantasy"
OUT = ROOT / "native" / "assets" / "ui"
WIDTH, HEIGHT = 392, 190
FADE = 64
SOURCES = {
    "crisis": "chronicle-illustrations-v1/crisis.png",
    "patronage": "chronicle-illustrations-v1/patronage.png",
    "study": "settlement-pieces-v4/study.webp",
    "vigil": "settlement-pieces-v4/vigil.webp",
}

mask = Image.new("L", (WIDTH, HEIGHT))
ImageDraw.Draw(mask).rounded_rectangle((0, 0, WIDTH - 1, HEIGHT - 1), radius=6, fill=255)
fade = Image.new("L", (WIDTH, 1), 0)
for name, source in SOURCES.items():
    with Image.open(ART / source) as illustration:
        card = ImageOps.fit(illustration.convert("RGBA"), (WIDTH, HEIGHT), Image.Resampling.LANCZOS)
    for offset in range(FADE):
        fade.paste(round(255 * offset / (FADE - 1)), (0, 0, WIDTH, 1))
        mask_line = (0, HEIGHT - FADE + offset, WIDTH, HEIGHT - FADE + offset + 1)
        card.paste((36, 39, 33, 255), mask_line, fade)
    card.putalpha(mask)
    card.save(OUT / f"dossier-{name}.png", optimize=True)
