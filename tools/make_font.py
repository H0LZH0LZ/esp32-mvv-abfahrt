#!/usr/bin/env python3
"""Erzeugt firmware/core/fonts.h aus Fira Sans Condensed (SIL Open Font License 1.1, tools/fonts/).

    pip install pillow fonttools
    python3 tools/make_font.py

Proportionale Schrift mit 4 Bit Deckkraft je Pixel. Nur nötig, wenn Größen oder Zeichen dazukommen.
"""
from pathlib import Path

from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
CHARS = ("".join(map(chr, range(0x20, 0x7F))) + "ÀÁÂÄÇÈÉÊËÍÎÓÔÖØÚÜßàáâäåæçèéêëíîïñòóôöøùúûüý"
         "ČčĆćĎďĚěŁłŃńŇňŐőŘřŚśŠšŤťŮůŰűŻżŽž°·×–—…„“”‚‘’«»")
FONTS = [("M13", 500, 13), ("M16", 500, 16), ("M20", 500, 20), ("M24", 500, 24),
         ("B16", 700, 16), ("B18", 700, 18), ("B20", 700, 20), ("B24", 700, 24)]


def main():
    out = ["// ERZEUGT von tools/make_font.py aus Fira Sans Condensed – nicht von Hand ändern.",
           "// Copyright (c) 2012-2015, The Mozilla Foundation and Telefonica S.A., SIL Open Font License 1.1",
           "// (tools/fonts/OFL-FiraSans.txt). 4 Bit Deckkraft je Pixel, zeilenweise, linkes Pixel oben.",
           "#pragma once", '#include "draw.h"', ""]
    for name, weight, size in FONTS:
        files = [ROOT / f"tools/fonts/FiraSansCondensed-{weight}-{s}.ttf" for s in ("latin", "latin-ext")]
        maps = [TTFont(f).getBestCmap() for f in files]
        fonts = [ImageFont.truetype(str(f), size) for f in files]
        glyphs, data = [], []
        for ch in sorted(set(CHARS)):
            k = next((i for i, m in enumerate(maps) if ord(ch) in m), None)
            if k is None:
                raise SystemExit(f"Nicht in der Schrift: {ch}")
            f = fonts[k]
            # Ziffern gleich breit, damit Uhr und Minuten nicht wackeln
            adv = f.getlength("0" if ch.isdigit() and ch.isascii() else ch)
            shift = (adv - f.getlength(ch)) / 2
            x0, y0, x1, y1 = f.getbbox(ch, anchor="ls")
            w, h = max(0, x1 - x0 + 1), max(0, y1 - y0)
            px = []
            if ch != " " and h:
                img = Image.new("L", (w, h))
                ImageDraw.Draw(img).text((-x0 + shift, -y0), ch, font=f, fill=255, anchor="ls")
                px = [round(v / 17) for v in img.tobytes()]
            else:
                w = h = 0
            glyphs.append(f"{{0x{ord(ch):04X},{w},{h},{x0 if w else 0},{y0 if w else 0},{round(adv * 16)},{len(data)}}}")
            if len(px) & 1:
                px.append(0)
            data += [px[i] << 4 | px[i + 1] for i in range(0, len(px), 2)]
        cap = -fonts[0].getbbox("H", anchor="ls")[1]
        out += [f"static const Glyph {name}_G[] = {{"]
        out += ["  " + ",".join(glyphs[i:i + 6]) + "," for i in range(0, len(glyphs), 6)] + ["};"]
        out += [f"static const uint8_t {name}_D[] = {{"]
        out += [",".join(map(str, data[i:i + 40])) + "," for i in range(0, len(data), 40)] + ["};"]
        out += [f"static const Font {name} = {{{name}_G, {name}_D, {len(glyphs)}, {cap}}};", ""]
        print(f"{name}: {len(glyphs)} Zeichen, {len(data)} Bytes, Versalhöhe {cap}")
    (ROOT / "firmware/core/fonts.h").write_text("\n".join(out), encoding="utf-8")


if __name__ == "__main__":
    main()
