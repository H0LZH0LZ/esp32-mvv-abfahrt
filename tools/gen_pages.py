#!/usr/bin/env python3
"""Baut aus web/ alles, was der Browser bekommt:

  firmware/webpage.h     Einstellungsseite des Geräts (gzip) und Schrift
  <site>/demo/           dieselbe Einstellungsseite mit simuliertem Gerät
  <site>/naehe/          „In meiner Nähe“: Zwischenseite für das Gerät
  <site>/karte/          Fahrplankarte
  <site>/sim.js          Tafel als WebAssembly für die Projektseite

Aufruf:  python3 tools/gen_pages.py                      nur firmware/webpage.h
         python3 tools/gen_pages.py tafel.wasm <site>    alles (macht tools/build_web.sh)
"""
import base64
import gzip
import hashlib
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NOTE = "ERZEUGT von tools/gen_pages.py, nicht von Hand ändern."
DEMO = ('<p class="demo" data-i="demo"><b>Demo:</b> Das ist die Seite, die dein Board ausliefert. Hier ist alles simuliert, '
        'die <b>Abfahrtszeiten sind erfunden</b>. Haltestellen und Linien stammen aus den offenen Daten des MVV (CC BY).</p>')


def read(p):
    return (ROOT / p).read_text(encoding="utf-8")


def c_array(name, data):
    rows = (",".join(map(str, data[i:i + 32])) for i in range(0, len(data), 32))
    return f"static const uint8_t {name}[] PROGMEM = {{\n" + ",\n".join(rows) + f"\n}};\nstatic const size_t {name}_LEN = {len(data)};\n"


def main():
    page, sim = read("web/index.html"), read("web/sim.js")
    # Das Gerät braucht nur drawFrame, nicht den Simulator
    draw = sim[sim.index("/* Bilddaten"):sim.index("window.DEMO_STOPS")]
    device = page.replace("/*SIM*/", draw).replace("<script>/*MOCK*/</script>\n", "")
    device = re.sub(r"<!--.*?-->\n?", "", device, flags=re.S)
    gz = gzip.compress(device.encode(), 9, mtime=0)
    font = (ROOT / "web/font.woff2").read_bytes()
    # Gepackte Daten fallen je nach Python- und zlib-Version anders aus. Darum zählt die Prüfsumme des
    # Inhalts: Ist sie gleich, bleibt die Datei unverändert (GitHub Actions prüft das).
    tag = "// Prüfsumme des Inhalts: " + hashlib.sha256(device.encode() + font).hexdigest()
    target = ROOT / "firmware/webpage.h"
    if not target.exists() or tag not in target.read_text(encoding="utf-8")[:1000]:
        target.write_text(
            f"// {NOTE}\n// Quelle: web/index.html; Schrift Raleway, SIL Open Font License (web/font-OFL.txt)\n{tag}\n"
            "#pragma once\n#include <Arduino.h>\n\n" + c_array("PAGE_GZ", gz) + c_array("FONT_WOFF2", font), encoding="utf-8")
    print(f"Einstellungsseite: {len(device.encode())} Bytes, komprimiert {len(gz)}")
    if len(sys.argv) < 3:
        return
    wasm = base64.b64encode(Path(sys.argv[1]).read_bytes()).decode()
    full, site = f"/* {NOTE} */\nwindow.TAFEL_WASM='{wasm}';\n{sim}", Path(sys.argv[2])
    (site / "demo").mkdir(parents=True, exist_ok=True)
    (site / "sim.js").write_text(full, encoding="utf-8")
    demo = page.replace("/*SIM*/", full).replace("/*MOCK*/", read("web/naehe.js") + read("web/mock-api.js")).replace("<!--DEMO-->", DEMO)
    demo = demo.replace("<title>MVV-Abfahrtstafel</title>", "<title>MVV-Abfahrtstafel – Demo</title>")
    demo = demo.replace("</head>", "<style>\n" + read("web/board.css") + "</style></head>", 1)
    (site / "demo/index.html").write_text(demo, encoding="utf-8")
    shutil.copy(ROOT / "web/font.woff2", site / "demo/font.woff2")
    css = page[page.index("<style>") + 7:page.index("</style>")].replace("url(font.woff2)", "url(../demo/font.woff2)")
    (site / "naehe").mkdir(exist_ok=True)
    (site / "naehe/index.html").write_text(
        read("web/naehe.html").replace("/*CSS*/", css).replace("/*NAEHE*/", read("web/naehe.js")), encoding="utf-8")
    (site / "karte").mkdir(exist_ok=True)
    (site / "karte/index.html").write_text(read("web/karte.html").replace("/*CSS*/", css), encoding="utf-8")
    shutil.copy(ROOT / "web/karte-daten.json", site / "karte/karte-daten.json")
    shutil.copy(ROOT / "web/karte-busse.json", site / "karte/karte-busse.json")
    shutil.copy(ROOT / "web/haltestellen.json", site / "demo/haltestellen.json")


if __name__ == "__main__":
    main()
