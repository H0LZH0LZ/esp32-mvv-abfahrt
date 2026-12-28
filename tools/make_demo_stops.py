#!/usr/bin/env python3
"""Erzeugt web/haltestellen.json für Demo und Projektseite: alle MVV-Haltestellen mit Lage, Linien, Zielen und
ungefährem Takt. Auch „In meiner Nähe“ benutzt die Datei.

    python3 tools/make_demo_stops.py gesamt_gtfs.zip MVV_Haltestellen_Report.csv

Beide Dateien stehen unter https://www.mvv-muenchen.de/service-hilfe/mvv-content-fuer-entwickler
(CC BY, Münchner Verkehrs- und Tarifverbund GmbH (MVV)). Gezählt wird ein normaler Werktag. Dauert etwa eine Minute.
"""
import collections
import csv
import datetime
import io
import json
import re
import sys
import zipfile
from pathlib import Path
from zoneinfo import ZoneInfo

import ziele

ROOT = Path(__file__).resolve().parent.parent
MODES = {"S-Bahn": 0, "U-Bahn": 1, "Tram": 2, "Bus": 3, "Zug": 4}
PER_STOP = 30                              # häufigste Fahrtziele je Haltestelle
TAKTE = (5, 10, 15, 20, 30, 40, 60, 120)


def main():
    z = zipfile.ZipFile(sys.argv[1])
    rows = lambda f: csv.DictReader(io.TextIOWrapper(z.open(f), "utf-8-sig"))
    feed = next(rows("feed_info.txt"))
    start = datetime.datetime.strptime(feed["feed_start_date"], "%Y%m%d").date()
    day = start + datetime.timedelta(days=35)              # nach den Weihnachtsferien
    day += datetime.timedelta(days=(1 - day.weekday()) % 7)  # ein Dienstag
    key = day.strftime("%Y%m%d")
    active = {r["service_id"] for r in rows("calendar.txt")
              if r[day.strftime("%A").lower()] == "1" and r["start_date"] <= key <= r["end_date"]}
    for r in rows("calendar_dates.txt"):
        if r["date"] == key:
            (active.add if r["exception_type"] == "1" else active.discard)(r["service_id"])

    lines = {}
    for r in rows("routes.txt"):
        n = r["route_short_name"].replace(" ", "")
        n = "AST" if n.startswith("AST") else n        # „AST Füssen Route West“: Anruf-Sammel-Taxi
        mode = ("Zug" if r["route_type"] == "2" else "Bus" if r["route_type"] == "3" else "U-Bahn" if r["route_type"] == "1" else
                "S-Bahn" if re.fullmatch(r"S\d+", n) else "Tram")
        lines[r["route_id"]] = (n, MODES[mode])
    trips = {r["trip_id"]: (*lines[r["route_id"]], " ".join(r["trip_headsign"].split())) for r in rows("trips.txt") if r["service_id"] in active and r["route_id"] in lines}
    names, platform = {}, {}
    for r in rows("stops.txt"):
        sid = r["parent_station"] or r["stop_id"]
        if r["location_type"] == "1" or not r["parent_station"]:
            names[sid] = r["stop_name"], r["stop_lat"], r["stop_lon"]
        m = re.search(r"(?:Gleis|Gl\.|Pos\.|Bstg\.|Steig) ?(\d+)", r["platform_code"])
        platform[r["stop_id"]] = (sid, m[1] if m else "")

    last = {}                              # letzter Halt je Fahrt, für eindeutige Ziele
    reader = csv.reader(io.TextIOWrapper(z.open("stop_times.txt"), "utf-8-sig"))
    head = next(reader)
    ti, si, qi = (head.index(k) for k in ("trip_id", "stop_id", "stop_sequence"))
    for r in reader:
        if r[ti] in trips and int(r[qi]) >= last.get(r[ti], (0, ""))[0]:
            last[r[ti]] = int(r[qi]), r[si]
    end = {t: names[platform[s][0]][0] for t, (_, s) in last.items()}
    vague = ziele.unclear({(trips[t][2], n) for t, n in end.items()})
    trips = {t: (a, b, ziele.clear(d, end.get(t), vague)) for t, (a, b, d) in trips.items()}
    print(len(vague), "mehrdeutige Ziele ausgeschrieben:", sorted(vague)[:20])

    count, plats = collections.defaultdict(collections.Counter), collections.defaultdict(collections.Counter)
    prev = None                            # die letzte Zeile einer Fahrt ist nur Ankunft
    reader = csv.reader(io.TextIOWrapper(z.open("stop_times.txt"), "utf-8-sig"))
    head = next(reader)
    ti, si, pi = head.index("trip_id"), head.index("stop_id"), head.index("pickup_type")
    for r in reader:
        if prev and prev[0] == r[ti] and prev[2] != "1":
            t = trips.get(prev[0])
            if t and t[2]:
                sid, p = platform[prev[1]]
                count[sid][t] += 1
                plats[sid, t][p] += 1
        prev = (r[ti], r[si], r[pi])

    places = {}
    with open(sys.argv[2], encoding="utf-8-sig") as f:
        for r in csv.DictReader(f, delimiter=";"):
            geo = [round(float(r[k].replace(",", ".")) * 1e5) if r[k] else None for k in ("WGS84 X", "WGS84 Y")]
            places[r["Globale ID"]] = (r["Name ohne Ort"], r["Ort"], geo)
    # Ostallgäu und Kaufbeuren (im MVV seit 1.1.2027) stehen erst zum Teil in der Haltestellenliste, der Fahrplan kennt sie schon ganz
    for sid, (full, lat, lon) in names.items():
        if sid.startswith(("de:09777:", "de:09762:")) and sid not in places and lat:
            town, _, name = full.partition(", ")
            places[sid] = name or town, town, [round(float(lat) * 1e5), round(float(lon) * 1e5)]
    line_ix, dest_ix, stops = {}, {}, []
    for sid, c in count.items():
        if sid not in places:              # außerhalb des Verbundgebiets
            continue
        name, place, geo = places[sid]
        svc = []
        for (line, mode, dest), n in c.most_common(PER_STOP):
            every = min(TAKTE, key=lambda x: abs(x - 1080 / n))        # 18 Stunden Betrieb
            if n < 5 and len(svc) >= 24:    # Einzelfahrten nur, wo sonst wenig fährt
                continue
            svc += [line_ix.setdefault((line, mode), len(line_ix)), dest_ix.setdefault(dest, len(dest_ix)), every,
                    plats[sid, (line, mode, dest)].most_common(1)[0][0]]
        stops.append([sid, name, place, svc, *geo])       # Breite, Länge in 1/100000 Grad
    stops.sort(key=lambda s: (s[1], s[2]))
    out = {"quelle": f"Münchner Verkehrs- und Tarifverbund GmbH (MVV), CC BY, GTFS-Version {feed['feed_version']}, abgerufen am "
                     f"{datetime.datetime.fromtimestamp(Path(sys.argv[1]).stat().st_mtime, ZoneInfo('Europe/Berlin')):%d.%m.%Y}, bearbeitet", "linien": list(line_ix), "ziele": list(dest_ix), "halte": stops}
    text = json.dumps(out, ensure_ascii=False, separators=(",", ":"))
    (ROOT / "web/haltestellen.json").write_text(text, encoding="utf-8")
    print(day, len(stops), "Haltestellen,", len(line_ix), "Linien,", len(dest_ix), "Ziele,", len(text.encode()) // 1024, "KB")


if __name__ == "__main__":
    main()
