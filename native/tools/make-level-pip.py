"""Cut the level-up pip from the carved window corner, as the browser does.

vassal-level-up-modal-pixi.js studTexture: the amber stud at (6, 5), 10 px
square, of window-corner-tl.png. RmlUi image decorators take no source
rectangle outside sprite sheets, so the stud is cut here.
Run: python native/tools/make-level-pip.py
Writes native/assets/ui/level-pip.png.
"""
import pathlib

from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[2]
corner = Image.open(ROOT / 'images' / 'dark-fantasy' / 'class-picker-frames-v1' / 'window-corner-tl.png').convert('RGBA')
corner.crop((6, 5, 16, 15)).resize((40, 40), Image.LANCZOS).save(ROOT / 'native' / 'assets' / 'ui' / 'level-pip.png', optimize=True)
print('Level pip written')
