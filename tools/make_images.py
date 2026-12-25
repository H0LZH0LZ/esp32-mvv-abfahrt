#!/usr/bin/env python3
"""Erzeugt die Bilder für README und Projektseite (docs/img/) aus dem Zeichencode der Firmware.

    pip install pillow        (dazu g++ oder clang++ und einmal tests/run.sh für ArduinoJson)
    python3 tools/make_images.py

Alle Bilder zeigen erfundene Beispieldaten (emu/demo.cpp).
"""
import glob
import os
import subprocess
import tempfile
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "docs/img"
PICK = {"blau": "v0-4-0", "schwarz": "v1-4-0", "fussweg": "v0-4-1", "alt": "z0-alt", "blau-5": "v0-5-1", "schwarz-5": "v1-5-1",
        "blau-en": "z0-en"}


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        exe = f"{tmp}/preview"
        subprocess.run([os.environ.get("CXX", "g++"), "-std=c++17", "-O2", "-isystem", ROOT / ".pio/libdeps/t-display-s3/ArduinoJson/src",
                        "-o", exe, ROOT / "tools/preview.cpp", ROOT / "emu/demo.cpp", *glob.glob(str(ROOT / "firmware/core/*.cpp"))], check=True)
        subprocess.run([exe, tmp], check=True)
        big = lambda n: Image.open(f"{tmp}/{n}.ppm").convert("RGB").resize((640, 340), Image.NEAREST)
        for name, src in PICK.items():
            big(src).save(OUT / f"{name}.png", optimize=True)
        frames = [Image.open(f).convert("RGB").resize((640, 340), Image.NEAREST) for f in sorted(glob.glob(f"{tmp}/g*.ppm"))]
        pal = frames[0].quantize(128)
        frames = [f.quantize(palette=pal, dither=Image.Dither.NONE) for f in frames]
        frames[0].save(OUT / "tafel.gif", save_all=True, append_images=frames[1:], duration=100, loop=0, optimize=True)
    for f in sorted(OUT.iterdir()):
        print(f.name, f.stat().st_size // 1024, "KB")


if __name__ == "__main__":
    main()
