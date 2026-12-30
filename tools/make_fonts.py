#!/usr/bin/env python3
"""Erzeugt die geglätteten Schriften assets/fonts*/*.vlw aus TTF-Dateien.

    pip install freetype-py
    python tools/make_fonts.py <Ordner mit IBMPlexSansCondensed-*.ttf>

Die TTFs liegen z. B. im Repo epi unter 7in5/infotafel/fonts. Nur nötig, wenn
Größen oder Zeichenvorrat geändert werden.
"""
import struct
import sys
from pathlib import Path

import freetype

ASSETS = Path(__file__).resolve().parent.parent / "assets"
# Ordner: Vergrößerung gegenüber 320x240
SIZES = {"fonts": 1, "fonts480": 4 / 3}
TEXT = "".join(map(chr, range(0x21, 0x7F))) + "°·ÄÖÜßäöüàáâçèéêëíîóôúñ€–−…"
DIGITS = "0123456789,.−-°€$% "
FONTS = {                       # Name: (Schnitt, Pixelgröße, Zeichen)
    "klein": ("Medium", 14, TEXT),
    "text": ("SemiBold", 17, TEXT),
    "titel": ("Bold", 21, TEXT),
    "zahl": ("Bold", 31, DIGITS),
    "gross": ("Bold", 54, "0123456789−°"),
}


def make(ttf, size, chars):
    face = freetype.Face(str(ttf))
    face.set_pixel_sizes(0, size)
    table, bitmaps = b"", b""
    codes = sorted(set(map(ord, chars)) - {0x20})
    for code in codes:
        if not face.get_char_index(code):
            sys.exit(f"{ttf.name}: Zeichen U+{code:04X} fehlt")
        face.load_char(code, freetype.FT_LOAD_RENDER | freetype.FT_LOAD_TARGET_LIGHT)
        g, b = face.glyph, face.glyph.bitmap
        table += struct.pack(">7i", code, b.rows, b.width, round(g.advance.x / 64),
                             g.bitmap_top, g.bitmap_left, 0)
        for row in range(b.rows):
            bitmaps += bytes(b.buffer[row * b.pitch:row * b.pitch + b.width])
    m = face.size
    header = struct.pack(">6i", len(codes), 11, size, 0, m.ascender // 64, -m.descender // 64)
    return header + table + bitmaps


def main():
    src = Path(sys.argv[1])
    for folder, scale in SIZES.items():
        out = ASSETS / folder
        out.mkdir(parents=True, exist_ok=True)
        for name, (style, size, chars) in FONTS.items():
            data = make(src / f"IBMPlexSansCondensed-{style}.ttf", round(size * scale), chars)
            (out / f"{name}.vlw").write_bytes(data)
            print(f"{folder}/{name}.vlw: {len(data)} Bytes")


if __name__ == "__main__":
    main()
