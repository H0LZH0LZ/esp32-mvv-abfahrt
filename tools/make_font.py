#!/usr/bin/env python3
"""Erzeugt firmware/core/fonts.h aus Raleway (SIL Open Font License 1.1, tools/fonts/).

    pip install pillow fonttools brotli
    python3 tools/make_font.py

Proportionale Schrift mit 4 Bit Deckkraft je Pixel. Nur nötig, wenn Größen oder Zeichen dazukommen.
Die Namen (M24 ...) sind nur Bezeichnungen: Raleway läuft breit und ist darum kleiner gesetzt, als der Name sagt.
N20 und N24 sind für Uhr und Minuten: größer und mit gleich breiten Ziffern.
"""
import io
import math
from pathlib import Path

from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
CHARS = ("".join(map(chr, range(0x20, 0x7F))) + "ÀÁÂÄÇÈÉÊËÍÎÓÔÖØÚÜßàáâäåæçèéêëíîïñòóôöøùúûüý"
         "ČčĆćĎďĚěŁłŃńŇňŐőŘřŚśŠšŤťŮůŰűŻżŽž°·×–—…„“”‚‘’«»")
FONTS = [("M13", 600, 11.5), ("M16", 600, 14), ("M20", 600, 17), ("M24", 600, 20.5),
         ("B16", 700, 14.5), ("B18", 700, 14.5), ("B20", 700, 17.5), ("N20", 700, 19), ("N24", 700, 23)]
LNUM = ["lnum"]                            # Ziffern in Höhe der Großbuchstaben, Raleway hat sonst Mediävalziffern


def main():
    out = ["// ERZEUGT von tools/make_font.py aus Raleway – nicht von Hand ändern.",
           "// Copyright 2010 The Raleway Project Authors, SIL Open Font License 1.1",
           "// (tools/fonts/OFL-Raleway.txt). 4 Bit Deckkraft je Pixel, zeilenweise, linkes Pixel oben.",
           "#pragma once", '#include "draw.h"', ""]
    for name, weight, size in FONTS:
        maps, fonts = [], []
        for part in ("latin", "latin-ext"):
            t = instantiateVariableFont(TTFont(ROOT / f"tools/fonts/raleway-{part}-wght-normal.woff2"), {"wght": weight})
            t.flavor = None
            buf = io.BytesIO()
            t.save(buf)
            buf.seek(0)
            maps.append(t.getBestCmap())
            fonts.append(ImageFont.truetype(buf, size))
        glyphs, data = [], []
        for ch in sorted(set(CHARS)):
            k = next((i for i, m in enumerate(maps) if ord(ch) in m), None)
            if k is None:
                raise SystemExit(f"Nicht in der Schrift: {ch}")
            f = fonts[k]
            # Ziffern von Uhr und Minuten gleich breit, damit nichts wackelt. Etwas enger als die 0, sonst klafft neben der 1 eine Lücke
            own = f.getlength(ch, features=LNUM)
            adv = f.getlength("0", features=LNUM) * .93 if name[0] == "N" and ch.isdigit() and ch.isascii() else own
            if ch == " " and size < 15:
                adv *= 1.3                 # kleine Texte: sonst kleben die Wörter zusammen
            shift = (adv - own) / 2
            x0, y0, x1, y1 = f.getbbox(ch, anchor="ls", features=LNUM)
            x0 += min(0, math.floor(shift))
            w, h = max(0, x1 - x0 + 1), max(0, y1 - y0)
            px = []
            if ch != " " and h:
                img = Image.new("L", (w, h))
                ImageDraw.Draw(img).text((-x0 + shift, -y0), ch, font=f, fill=255, anchor="ls", features=LNUM)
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
