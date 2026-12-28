#!/usr/bin/env python3
"""Baut aus web/ alles, was der Browser bekommt:

  firmware/webpage.h     Einstellungsseite des Geräts (gzip) und Schrift
  firmware/mappage.h     Fahrplankarte des Geräts (gzip)
  firmware/mapdata.h     Fahrplan für diese Karte (gzip), ändert sich nur mit neuen Daten
  <site>/demo/           dieselbe Einstellungsseite mit simuliertem Gerät
  <site>/naehe/          „In meiner Nähe“: Zwischenseite für das Gerät
  <site>/karte/          Fahrplankarte
  <site>/sim.js          Tafel als WebAssembly für die Projektseite

Aufruf:  python3 tools/gen_pages.py                      nur die Dateien in firmware/
         python3 tools/gen_pages.py tafel.wasm <site>    alles (macht tools/build_web.sh)
"""
import base64
import gzip
import hashlib
import html
import json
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


def header(name, source, parts, mark=None):
    """Schreibt eine Datei mit eingebetteten Seiten. Gepackte Daten fallen je nach Python- und zlib-Version anders aus. Darum zählt
    die Prüfsumme des Inhalts: Ist sie gleich, bleibt die Datei unverändert (GitHub Actions prüft das)."""
    sha = hashlib.sha256(b"".join(d for _, d in parts)).hexdigest()
    tag, target = "// Prüfsumme des Inhalts: " + sha, ROOT / "firmware" / name
    if target.exists() and tag in target.read_text(encoding="utf-8")[:1000]:
        return
    body = "".join(c_array(n, gzip.compress(d, 9, mtime=0) if n.endswith("_GZ") else d) for n, d in parts)
    if mark:   # Kennung für den Browser: unverändert, also nicht noch einmal laden
        body = f'static const char {mark}[] = "\\"{sha[:16]}\\"";\n' + body
    target.write_text(f"// {NOTE}\n// Quelle: {source}\n{tag}\n#pragma once\n#include <Arduino.h>\n\n" + body, encoding="utf-8")


def sections(page, project):
    """Menüpunkte unter „Abschnitte“ von Einstellungsseite und Projektseite, damit die Karte dieselben zeigt"""
    english = dict(re.findall(r"[{,](\w+):'((?:[^'\\]|\\.)*)'", page[page.index("const EN={"):]))
    nav = lambda s: s[s.index('<nav id="nav"'):s.index("</nav>")]
    demo = [[h, html.unescape(t), html.unescape(english.get(k, t))] for h, k, t in re.findall(r'<a href="(#\w+)"(?: data-i="(\w+)")?>(.*?)</a>', nav(page))]
    own = [[h, html.unescape(d), html.unescape(e)] for h, d, e in
           re.findall(r'<a href="(#[\w-]+)"><span data-l="de">(.*?)</span><span data-l="en">(.*?)</span></a>', nav(project))]
    assert len(demo) >= 7 and len(own) >= 9, (demo, own)
    return demo, own


def main():
    page, sim = read("web/index.html"), read("web/sim.js")
    # Das Gerät braucht nur drawFrame, nicht den Simulator
    draw = sim[sim.index("/* Bilddaten"):sim.index("window.DEMO_STOPS")]
    device = page.replace("/*SIM*/", draw).replace("<script>/*MOCK*/</script>\n", "")
    device = re.sub(r"<!--.*?-->\n?", "", device, flags=re.S)
    gz = gzip.compress(device.encode(), 9, mtime=0)
    font = (ROOT / "web/font.woff2").read_bytes()
    header("webpage.h", "web/index.html; Schrift Raleway, SIL Open Font License (web/font-OFL.txt)", [("PAGE_GZ", device.encode()), ("FONT_WOFF2", font)])
    css = page[page.index("<style>") + 7:page.index("</style>")]
    demo_items, own_items = sections(page, read("web/projekt.html"))
    fill = lambda s, **lists: s.replace("/*ABSCHNITTE*/{}", json.dumps(lists, ensure_ascii=False, separators=(",", ":")))
    mine = fill(read("web/karte.html"), demo=demo_items).replace("/*CSS*/", css.replace("url(font.woff2)", "url(/font.woff2)"))
    assert mine.count("const DEVICE=false;") == 1
    header("mappage.h", "web/karte.html", [("MAP_PAGE_GZ", mine.replace("const DEVICE=false;", "const DEVICE=true;").encode())], "MAP_PAGE_TAG")
    names = {h[0] for h in json.loads(read("web/karte-daten.json"))["halte"]}
    nodes = re.findall(r'\{"de:[\d:]+", "([^"]+)", LIVE_\w+\}', read("firmware/core/live.cpp"))
    assert nodes and set(nodes) <= names, f"live.cpp: Knoten ohne Halt auf der Karte: {set(nodes) - names}"
    bus = json.loads(read("web/karte-busse.json"))["knoten"]
    ids = "".join(f'  "{x}",{chr(10) if i % 6 == 5 else ""}' for i, x in enumerate(bus))
    (ROOT / "firmware/core/live_bus.h").write_text(f"// {NOTE}\n// Knoten der Live-Busse aus web/karte-busse.json, Daten: MVV, CC BY\n#pragma once\nstatic const char* const LIVE_BUS_IDS[] = {{\n{ids}\n}};\n", encoding="utf-8")
    header("mapdata.h", "web/karte-daten.json und web/karte-busse.json, Daten: MVV, CC BY",
           [("MAP_DATA_GZ", (ROOT / "web/karte-daten.json").read_bytes()), ("MAP_BUS_GZ", (ROOT / "web/karte-busse.json").read_bytes())], "MAP_DATA_TAG")
    print(f"Einstellungsseite: {len(device.encode())} Bytes, komprimiert {len(gz)}")
    if len(sys.argv) < 3:
        return
    wasm = base64.b64encode(Path(sys.argv[1]).read_bytes()).decode()
    full, site = f"/* {NOTE} */\nwindow.TAFEL_WASM='{wasm}';\n{sim}", Path(sys.argv[2])
    (site / "demo").mkdir(parents=True, exist_ok=True)
    (site / "sim.js").write_text(full, encoding="utf-8")
    demo = page.replace("/*SIM*/", full).replace("/*MOCK*/", read("web/naehe.js") + read("web/mock-api.js")).replace("<!--DEMO-->", DEMO)
    demo = re.sub(r'href="karte/\??', 'href="../karte/?von=demo&amp;', demo)
    demo = re.sub(r"<!--SEITEN-->.*?<!--/SEITEN-->", '<h3 data-i="pages">Seiten</h3>\n<a id="proj" href="../" data-base="../" data-i="projw">Projektseite</a>\n'
                  '<a href="./" class="cur" aria-current="page">Demo</a>\n', demo, count=1, flags=re.S)
    demo = demo.replace("<title>MVV-Abfahrtstafel</title>", "<title>MVV-Abfahrtstafel – Demo</title>")
    demo = demo.replace("</head>", "<style>\n" + read("web/board.css") + "</style></head>", 1)
    demo = demo.replace("</body>", "<script src=\"tasten.js\"></script>\n<script>boardKeys.demo('#lcd','.pcb [data-k=boot]','.pcb [data-k=key]')</script>\n</body>", 1)
    (site / "demo/index.html").write_text(demo, encoding="utf-8")
    shutil.copy(ROOT / "web/tasten.js", site / "demo/tasten.js")   # Tasten am gezeichneten Board, auch für die Projektseite
    shutil.copy(ROOT / "web/font.woff2", site / "demo/font.woff2")
    css = css.replace("url(font.woff2)", "url(../demo/font.woff2)")
    (site / "naehe").mkdir(exist_ok=True)
    (site / "naehe/index.html").write_text(
        read("web/naehe.html").replace("/*CSS*/", css).replace("/*NAEHE*/", read("web/naehe.js")), encoding="utf-8")
    (site / "karte").mkdir(exist_ok=True)
    (site / "karte/index.html").write_text(fill(read("web/karte.html"), demo=demo_items, projekt=own_items).replace("/*CSS*/", css), encoding="utf-8")
    shutil.copy(ROOT / "web/karte-daten.json", site / "karte/karte-daten.json")
    shutil.copy(ROOT / "web/karte-busse.json", site / "karte/karte-busse.json")
    shutil.copy(ROOT / "web/haltestellen.json", site / "demo/haltestellen.json")


if __name__ == "__main__":
    main()
