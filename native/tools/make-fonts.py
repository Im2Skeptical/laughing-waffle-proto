"""Derive the native titling faces from the browser's Libron web fonts.

The browser draws headings in Libron with font-variant small-caps, which
Chromium renders with Libron's own `smcp` glyphs. RmlUi does no OpenType
shaping, so the small-caps face maps code points straight to those glyphs.
It also carries the default Latin pair advances in FreeType's legacy kern table.
Both faces are Latin subsets in TrueType, because the native FreeType build
has no WOFF2 support.

Libron reserves its font name under the OFL, so the derived faces are renamed
"Waffle Titling" and "Waffle Titling SC". The OFL and copyright travel with
them as assets/ui/titling-OFL.txt.

Needs fontTools and brotli: python -m pip install fonttools brotli
Run: python native/tools/make-fonts.py
"""
import pathlib

from fontTools import subset
from fontTools.ttLib import TTFont, newTable
from fontTools.ttLib.tables._k_e_r_n import KernTable_format_0

ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'images' / 'fonts' / 'libron'
OUT = ROOT / 'native' / 'assets' / 'ui'

# Basic Latin, Latin-1, Latin Extended-A, general punctuation, arrows, minus.
UNICODES = [*range(0x20, 0x7F), *range(0xA0, 0x180), *range(0x2010, 0x2070), *range(0x2190, 0x2194), 0x2212]


def small_caps(font):
    """Glyph substitutions of the font's `smcp` feature."""
    gsub = font['GSUB'].table
    mapping = {}
    for record in gsub.FeatureList.FeatureRecord:
        if record.FeatureTag != 'smcp':
            continue
        for index in record.Feature.LookupListIndex:
            lookup = gsub.LookupList.Lookup[index]
            for table in lookup.SubTable:
                if lookup.LookupType == 7:
                    table = table.ExtSubTable
                if hasattr(table, 'mapping'):
                    mapping.update(table.mapping)
    return mapping


def latin_pair_lookups(font):
    """Read the default Latin horizontal kerning lookups in application order."""
    gpos = font['GPOS'].table
    latin = next(record.Script.DefaultLangSys for record in gpos.ScriptList.ScriptRecord if record.ScriptTag == 'latn')
    features = [gpos.FeatureList.FeatureRecord[index] for index in latin.FeatureIndex]
    lookups = []
    for feature in features:
        if feature.FeatureTag != 'kern':
            continue
        for index in feature.Feature.LookupListIndex:
            lookup = gpos.LookupList.Lookup[index]
            tables = []
            for pair in lookup.SubTable:
                if lookup.LookupType == 9:
                    pair = pair.ExtSubTable
                if pair.ValueFormat1 != 4 or pair.ValueFormat2 != 0:
                    raise ValueError('Expected horizontal first-glyph advances in Libron kern')
                if pair.Format == 1:
                    rows = {glyph: {value.SecondGlyph: value.Value1.XAdvance for value in row.PairValueRecord}
                            for glyph, row in zip(pair.Coverage.glyphs, pair.PairSet)}
                    tables.append((rows, None))
                elif pair.Format == 2:
                    rows = {glyph: [cell.Value1.XAdvance for cell in pair.Class1Record[pair.ClassDef1.classDefs.get(glyph, 0)].Class2Record]
                            for glyph in pair.Coverage.glyphs}
                    tables.append((rows, pair.ClassDef2.classDefs))
                else:
                    raise ValueError(f'Unexpected Libron pair positioning format {pair.Format}')
            lookups.append(tables)
    return lookups


def add_legacy_kern(font, lookups):
    # Flatten the UI's Basic Latin and curly quote pairs. Expanding all Latin
    # Extended classes would overflow the 16-bit version-0 subtable length.
    # The remapped cmap preserves distinct capital and small-cap pairs.
    title_chars = {*range(0x20, 0x7f), *range(0x2018, 0x2020)}
    glyphs = sorted({glyph for code, glyph in font.getBestCmap().items() if code in title_chars})
    pairs = {}
    for left in glyphs:
        for right in glyphs:
            adjustment = 0
            for tables in lookups:
                for rows, classes in tables:
                    row = rows.get(left)
                    if row is None:
                        continue
                    value = row.get(right) if classes is None else row[classes.get(right, 0)]
                    if value is not None:
                        adjustment += value
                        break
            if adjustment:
                pairs[left, right] = adjustment
    # The version-0 subtable has a 16-bit byte length and six bytes per pair.
    if 14 + 6 * len(pairs) > 0xffff:
        raise ValueError(f'Too many Libron Latin kerning pairs: {len(pairs)}')
    subtable = KernTable_format_0()
    subtable.version = 0
    subtable.coverage = 1  # Horizontal.
    subtable.kernTable = pairs
    kern = newTable('kern')
    kern.version = 0
    kern.kernTables = [subtable]
    font['kern'] = kern


def rename(font, family, style):
    names = font['name']
    full = f'{family} {style}' if style != 'Regular' else family
    postscript = f'{family.replace(" ", "")}-{style}'
    for record in list(names.names):
        if record.nameID in (1, 16):
            names.setName(family, record.nameID, record.platformID, record.platEncID, record.langID)
        elif record.nameID in (2, 17):
            names.setName(style, record.nameID, record.platformID, record.platEncID, record.langID)
        elif record.nameID == 4:
            names.setName(full, 4, record.platformID, record.platEncID, record.langID)
        elif record.nameID == 6:
            names.setName(postscript, 6, record.platformID, record.platEncID, record.langID)
        elif record.nameID == 3:
            names.setName(f'{postscript};derived from Libron', 3, record.platformID, record.platEncID, record.langID)


def derive(style, small):
    font = TTFont(SOURCE / f'Libron-{style}.woff2', recalcTimestamp=not small)
    font.flavor = None
    if small:
        lookups = latin_pair_lookups(font)
        mapping = small_caps(font)
        for table in font['cmap'].tables:
            for code, glyph in list(table.cmap.items()):
                # Chromium applies smcp to the whole run, so its small figures
                # and punctuation come along; capitals have no substitution.
                if glyph in mapping:
                    table.cmap[code] = mapping[glyph]
    options = subset.Options()
    options.layout_features = []
    options.name_IDs = ['*']
    options.notdef_outline = True
    subsetter = subset.Subsetter(options)
    subsetter.populate(unicodes=UNICODES)
    subsetter.subset(font)
    if small:
        add_legacy_kern(font, lookups)
    family = 'Waffle Titling SC' if small else 'Waffle Titling'
    rename(font, family, style)
    target = OUT / f'{family.replace(" ", "")}-{style}.ttf'
    font.save(target)
    print(target.relative_to(ROOT), target.stat().st_size)


def main():
    for style in ('Regular', 'Bold'):
        for small in (False, True):
            derive(style, small)
    notice = (SOURCE / 'COPYRIGHT').read_text(encoding='utf-8').strip()
    licence = (SOURCE / 'OFL.txt').read_text(encoding='utf-8')
    (OUT / 'titling-OFL.txt').write_text(
        'Waffle Titling and Waffle Titling SC are Latin subsets of Libron v0.32,\n'
        'with Libron\'s small-caps glyphs mapped to lowercase and Latin kerning\n'
        'available to FreeType in the SC faces.\n\n'
        + notice + '\n\n' + licence, encoding='utf-8', newline='\n')


if __name__ == '__main__':
    main()
