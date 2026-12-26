#!/usr/bin/env python3
"""Erzeugt web/karte-daten.json für die Fahrplankarte: S-Bahn, U-Bahn, Tram, Regionalzug,
Münchner Busse, ExpressBus und Nachtbus aus den offenen Daten des MVV.

    python3 tools/make_map.py gesamt_gtfs.zip Haltestellen_Tarifzonen.csv

Beide Dateien stehen unter https://www.mvv-muenchen.de/service-hilfe/mvv-content-fuer-entwickler
(CC BY, Münchner Verkehrs- und Tarifverbund GmbH (MVV)). Nach einem Fahrplanwechsel neu erzeugen.

Aufbau der Ausgabe (Zeiten in Sekunden):
  einseitig  Linien, bei denen die Gegenrichtung in den Daten fehlt
  halte    [[Name, Breite, Länge], …]                      1/100000 Grad
  plan     [[x, y], …]                                      Platz im Streckenplan (tools/karte_plan.py), je Halt
  knicke   {"Tramlinie|Halt|Halt": [[x, y], …]}             Knicke im Streckenplan zwischen zwei Halten
  buendel  [[Halt, Halt, [Linie, …]], …]                    Reihenfolge von links nach rechts, R = Regio
  regiobuendel  wie buendel, für die Regionalzüge auf ihrer eigenen Karte
  strich   {Linie: Linie}  Regionallinien, die sich im Plan einen Strich teilen
  ohne     [[[Linie, …], [Halt, …]], …]                    Strecken ohne Fahrten im Datensatz
  tramhalte {"Tramlinie|Halt": [x, y]}                      Tramhalt neben dem Bahnhof
  zonen    [z, …]                                           Tarifzone je Halt: 0 = M, 0.5 = M/1, 1 = 1 …, null = außerhalb
  linien   [[Name, Art, Hintergrund, zweite Farbe, Schrift], …]   Art: 0 S, 1 U, 2 Tram, 3 Bus, 4 Regio, 5 ExpressBus, 6 Nachtbus
  strecken [[Halt, …], …]                                  Weg zwischen zwei Halten, samt durchfahrener Stationen
  muster   [[Linie, Ziel, [Halt, …], [Fahrzeit, Standzeit, Strecke, …], {Kalender: [Startzeiten, je Differenz zur vorigen]}], …]
  kalender ["1011…", …]                                    ein Zeichen je Tag ab "von"
"""
import collections
import csv
import datetime
import heapq
import io
import json
import math
import re
import sys
import zipfile
from pathlib import Path

import karte_plan

ROOT = Path(__file__).resolve().parent.parent
DAYS = ("monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday")
BASE = {3: ("005262", "FFFFFF"), 5: ("2B8A7D", "FFFFFF"), 6: ("33468C", "FFFFFF"), 0: ("408335", "FFFFFF"), 1: ("0065AE", "FFFFFF"), 2: ("D82020", "FFFFFF"), 4: ("36387D", "FFFFFF")}


def colors():
    """Linienfarben aus der Firmware, damit sie nur an einer Stelle stehen"""
    src = (ROOT / "firmware/core/colors.cpp").read_text(encoding="utf-8")
    mode = {"M_SBAHN": 0, "M_UBAHN": 1, "M_TRAM": 2}
    out = {(mode[m], n): (bg, bg, fg) for m, n, bg, fg in re.findall(r'\{(M_\w+), "(\w+)", 0x(\w{6}), 0x(\w{6})\}', src)}
    for n, a, b in re.findall(r'line, "(U[78])"\)\) return \{rgb\(0x(\w{6})\), rgb\(0x(\w{6})\)', src):
        out[1, n] = (a, b, "FFFFFF")
    assert len(out) > 25, "Farben in colors.cpp nicht gefunden"
    return out


def seconds(t):
    h, m, s = t.split(":")
    return int(h) * 3600 + int(m) * 60 + int(s)


def main():
    z = zipfile.ZipFile(sys.argv[1])
    rows = lambda f: csv.DictReader(io.TextIOWrapper(z.open(f), "utf-8-sig"))
    date = lambda s: datetime.datetime.strptime(s, "%Y%m%d").date()
    feed = next(rows("feed_info.txt"))
    first, last = date(feed["feed_start_date"]), date(feed["feed_end_date"])
    n_days = (last - first).days + 1
    cal = collections.defaultdict(lambda: ["0"] * n_days)
    for r in rows("calendar.txt"):
        a, b = date(r["start_date"]), date(r["end_date"])
        for i in range(n_days):
            d = first + datetime.timedelta(days=i)
            if a <= d <= b and r[DAYS[d.weekday()]] == "1":
                cal[r["service_id"]][i] = "1"
    for r in rows("calendar_dates.txt"):
        i = (date(r["date"]) - first).days
        if 0 <= i < n_days:
            cal[r["service_id"]][i] = "1" if r["exception_type"] == "1" else "0"

    routes = {}
    for r in rows("routes.txt"):
        name, kind = r["route_short_name"].replace(" ", ""), r["route_type"]
        if kind == "3":                    # Münchner Stadt- und MetroBus, ExpressBus, Nachtbus; keine Regionalbusse
            if re.fullmatch(r"X\d+", name):
                routes[r["route_id"]] = (name, 5)
            elif re.fullmatch(r"N\d+", name) and name != "N19":
                routes[r["route_id"]] = (name, 6)
            elif r["route_color"] == "000000" and re.fullmatch(r"[5-9]\d|1\d\d", name):
                routes[r["route_id"]] = (name, 3)
        else:
            routes[r["route_id"]] = (name, 4 if kind == "2" else 1 if kind == "1" else 0 if re.fullmatch(r"S\d+", name) else 2)
    trips, both = {}, collections.defaultdict(set)
    for r in rows("trips.txt"):
        if r["route_id"] in routes and "1" in cal[r["service_id"]]:
            both[routes[r["route_id"]]].add(r["direction_id"])
            trips[r["trip_id"]] = (routes[r["route_id"]], " ".join(r["trip_headsign"].split()), "".join(cal[r["service_id"]]))
    parent, place = {}, {}
    for r in rows("stops.txt"):
        # Manchen Bahnsteigen fehlt der Verweis auf ihren Halt, dessen Kennung steckt in den ersten drei Teilen
        parent[r["stop_id"]] = r["parent_station"] or ":".join(r["stop_id"].split(":")[:3])
        place.setdefault(parent[r["stop_id"]], None)
        info = (re.sub(r" Gleis \d+$", "", r["stop_name"]), round(float(r["stop_lat"]) * 1e5), round(float(r["stop_lon"]) * 1e5))
        place[r["stop_id"]] = info
        if not place[parent[r["stop_id"]]]:
            place[parent[r["stop_id"]]] = info

    times = collections.defaultdict(list)
    reader = csv.reader(io.TextIOWrapper(z.open("stop_times.txt"), "utf-8-sig"))
    head = next(reader)
    ti, ai, di, si, qi = (head.index(k) for k in ("trip_id", "arrival_time", "departure_time", "stop_id", "stop_sequence"))
    for r in reader:
        if r[ti] in trips:
            times[r[ti]].append((int(r[qi]), seconds(r[ai]), seconds(r[di]), parent[r[si]]))

    def dist(a, b):
        (_, la, lo), (_, lb, lp) = place[a], place[b]
        return math.hypot(la - lb, (lo - lp) * math.cos(la / 1e5 * math.pi / 180))

    # Netz aus allen Abschnitten. Schienen von S-Bahn und Regio gehören zusammen
    group = lambda mode: 0 if mode == 4 else 3 if mode > 4 else mode
    net = collections.defaultdict(lambda: collections.defaultdict(set))
    for t, l in times.items():
        l.sort()
        l[:] = [x for i, x in enumerate(l) if not i or x[3] != l[i - 1][3]]
        for (_, _, _, a), (_, _, _, b) in zip(l, l[1:]):
            net[group(trips[t][0][1])][a].add(b)
            net[group(trips[t][0][1])][b].add(a)

    NORTH = {"Moosach", "München Hbf"}, {"Feldmoching", "München Hbf"}      # RB33 und RE25 fahren über Laim

    def way(g, a, b):
        """Fährt ein Zug durch, verläuft sein Weg über die Stationen dazwischen statt geradeaus. Viele kurze Abschnitte
        sind dabei günstiger als ein langer, der Umweg darf höchstens 30 % betragen
        (Hauptbahnhof–Dachau führt über Laim)."""
        # Nur S-Bahn und Regio fahren durch. S20 fährt zwischen Pasing und Heimeranplatz südlich an der Stammstrecke vorbei
        if g or {place[a][0], place[b][0]} == {"Pasing", "Heimeranplatz"}:
            return (a, b)
        direct, best, queue = dist(a, b), {}, [(0, 0, a, (a,))]
        limit = direct * 1.3 + 50
        if {place[a][0], place[b][0]} in NORTH:
            limit = direct * 2
        while queue:
            cost, length, x, path = heapq.heappop(queue)
            if x == b:
                return path
            if x in best:
                continue
            best[x] = cost
            for y in net[g][x]:
                d = dist(x, y)
                # RE4, RE5 und RB45 fahren über Markt Schwaben und Grafing, nicht über die kürzeren Nebenstrecken
                if y != b and place[y][0] in ("Ebersberg", "Kreuzstraße") or {place[x][0], place[y][0]} in NORTH:
                    continue
                if y not in best and length + d + dist(y, b) <= limit and not (x == a and y == b and len(net[g][a]) == 1):
                    heapq.heappush(queue, (cost + d ** 1.6, length + d, y, path + (y,)))
        return (a, b)

    stop_ix, line_ix, dest_ix, cal_ix, way_ix, cache = {}, {}, {}, {}, {}, {}
    ix = lambda table, k: table.setdefault(k, len(table))
    pattern = collections.defaultdict(lambda: collections.defaultdict(set))
    for t, l in times.items():
        if len(l) < 2:
            continue
        line, dest, days = trips[t]
        start = l[0][2]
        legs = []
        for (_, _, dep, a), (_, arr, dep2, b) in zip(l, l[1:]):
            k = (group(line[1]), a, b)
            if k not in cache:
                cache[k] = way(*k)
            legs += [max(0, arr - dep), max(0, dep2 - arr), cache[k]]
        pattern[line, dest or place[l[-1][3]][0], tuple(x[3] for x in l), tuple(legs)][days].add(start)
    tint, out = colors(), []
    for (line, dest, stops, legs), starts in sorted(pattern.items(), key=lambda p: (p[0][0][1], p[0][0][0], p[0][1], -len(p[0][2]))):
        packed = {}
        for days, s in starts.items():
            s = sorted(s)
            packed[ix(cal_ix, days)] = [b - a for a, b in zip([0] + s, s)]
        flat = [v if i % 3 < 2 else ix(way_ix, tuple(ix(stop_ix, x) for x in v)) for i, v in enumerate(legs)]
        out.append([ix(line_ix, line), ix(dest_ix, dest), [ix(stop_ix, x) for x in stops], flat, packed])
    # Lücke in den Daten: S-, U- oder Trambahn, die nur in einer Richtung fährt (Dezember 2026: S5)
    oneway = sorted(n for (n, m), d in both.items() if m < 3 and len(d) < 2)
    stops = list(stop_ix)
    zone = {}
    with open(sys.argv[2], encoding="utf-8-sig") as f:
        for r in csv.DictReader(f, delimiter=";"):
            v = [0 if x == "M" else int(x) for x in r["Tarifzone TSR"].split("/") if x == "M" or x.isdigit()]
            if v:
                zone[r["Globale ID"]] = sum(v) / len(v)
    print("S/U ohne Tarifzone:", sorted({place[x][0] for t, l in times.items() if trips[t][0][1] < 2 for *_, x in l if x not in zone}))
    geo = {s: ((place[s][2] / 1e5 - 11.57763) * 74290, (48.13641 - place[s][1] / 1e5) * 111320) for s in stops}
    pos, bends, tram, static = karte_plan.layout()
    at = collections.defaultdict(list)                     # Name -> Halte. Gleichnamige gibt es auch anderswo
    rail = {x for t, l in times.items() if trips[t][0][1] in (0, 1, 2, 4) for *_, x in l}
    for x in stops:
        if x in rail:
            at[place[x][0]].append(x)
    missing = sorted(set(at) - set(pos)), sorted(set(pos) - set(at))
    print("Ohne Platz im Plan:", missing[0], "· im Plan, aber ohne Halt:", missing[1])
    fixed = {s: pos[n] for n, l in at.items() if n in pos for s in l}
    plan = karte_plan.place_rest(geo, fixed)
    # Busse: jede Haltefolge nach Häufigkeit, lange Linien zuerst
    seq = collections.Counter()
    for t, l in times.items():
        if trips[t][0][1] in (3, 5, 6):
            seq[trips[t][0], tuple(x for *_, x in l)] += 1
    placed = {s: plan[s] for s in stops if s in rail}
    order = {5: 0, 3: 1, 6: 2}
    runs = [k[1] for k, n in sorted(seq.items(), key=lambda q: (order[q[0][0][1]], -len(q[0][1]) if q[1] > 40 else 0, -q[1]))]
    bus_bends = karte_plan.buses(runs, plan, placed)
    plan = {s: placed.get(s, plan[s]) for s in stops}
    # Strecken ohne Fahrten: ihre Halte kommen hinten dazu
    zones_by_name, extra = {}, []
    with open(sys.argv[2], encoding="utf-8-sig") as f:
        for r in csv.DictReader(f, delimiter=";"):
            v = [0 if x == "M" else int(x) for x in r["Tarifzone TSR"].split("/") if x == "M" or x.isdigit()]
            if v:
                zones_by_name.setdefault(r["Name mit Ort"], sum(v) / len(v))
    for part in karte_plan.ZONEN.strip().split(";"):
        n, z = part.strip().rsplit(" ", 1)
        zones_by_name[n] = float(z)
        for x in at.get(n, []):
            zone[x] = float(z)
    ohne = []
    for lines_, names_ in static:
        for n in names_:
            if n not in at:
                sid = "plan:" + n
                stop_ix[sid] = len(stop_ix)
                stops.append(sid)
                at[n], place[sid], plan[sid] = [sid], (n, 0, 0), pos[n]
                if n in zones_by_name:
                    zone[sid] = zones_by_name[n]
                extra.append(n + ("" if n in zones_by_name else " (ohne Zone)"))
        ohne.append([lines_, [stop_ix[at[n][0]] for n in names_]])
    print("Halte ohne Fahrten:", ", ".join(extra))
    knicke = {}
    # Tram je Linie, Nachtlinien fahren wie die Taglinie. Schlüssel: "" für S, U und Regio, sonst Nummer der Linie
    def line_ids(name):
        return [""] if not name else [i for (n, m), i in line_ix.items() if m == 2 and n.lstrip("N") == name]
    for (line, a, b), mid in bends.items():
        for x in at[a]:
            for y in at[b]:
                i, j = stop_ix[x], stop_ix[y]
                for l in line_ids(line):
                    knicke[f"{l}|{min(i, j)}|{max(i, j)}"] = mid if i < j else mid[::-1]
    for (x, y), mid in bus_bends.items():
        i, j = stop_ix[x], stop_ix[y]
        knicke[f"B|{min(i, j)}|{max(i, j)}"] = mid
    beside = {f"{l}|{stop_ix[s]}": xy for (line, n), xy in tram.items() for s in at[n] if xy != pos[n] for l in line_ids(line)}
    # Reihenfolge in den Bündeln, Linien als Nummer, R für Regio
    names = {n: i for (n, m), i in line_ix.items() if m != 4}
    bundles = []
    for row in karte_plan.BUNDLES.strip().splitlines():
        path, order = row.rsplit(":", 1)
        path = [p.strip() for p in path.split(";")]
        unknown = [p for p in path if p not in at] + [n for n in order.split() if n != "R" and n not in names]
        assert not unknown, f"BUNDLES: unbekannt {unknown}"
        order = [n if n == "R" else names[n] for n in order.split()]
        for a, b in zip(path, path[1:]):
            bundles += [[stop_ix[x], stop_ix[y], order] for x in at[a] for y in at[b]]
    # Regionalzüge: Linien mit gemeinsamem Strich zusammenfassen, Farben und Reihenfolge aus den Plänen
    regio_names, regio_bundles, strand = {n: i for (n, m), i in line_ix.items() if m == 4}, [], {}
    for part in karte_plan.REGIO_FARBEN.replace("\n", ";").split(";"):
        if part.strip():
            *names_, color = part.split()
            assert all(n in regio_names for n in names_), names_
            rgb = [int(color[i:i + 2], 16) for i in (0, 2, 4)]
            ink = "1B1B2B" if rgb[0] * .3 + rgb[1] * .59 + rgb[2] * .11 > 150 else "FFFFFF"
            for n in names_:
                strand[regio_names[n]] = regio_names[names_[0]]
                tint[4, n] = (color, color, ink)
    print("Regio ohne Farbe:", sorted(set(regio_names.values()) - set(strand)))
    for row in karte_plan.REGIO_BUNDLES.strip().splitlines():
        path, order = row.rsplit(":", 1)
        path = [p.strip() for p in path.split(";")]
        assert all(p in at for p in path), [p for p in path if p not in at]
        for a, b in zip(path, path[1:]):
            regio_bundles += [[stop_ix[x], stop_ix[y], [regio_names[n] for n in order.split()]] for x in at[a] for y in at[b]]
    lines = []
    for name, mode in line_ix:
        c = tint.get((mode, name), (BASE[mode][0], BASE[mode][0], BASE[mode][1]))
        lines.append([name, mode, *c])
    data = {"quelle": f"Münchner Verkehrs- und Tarifverbund GmbH (MVV), CC BY, GTFS-Version {feed['feed_version']}, bearbeitet",
            "version": feed["feed_version"], "von": first.isoformat(), "tage": n_days, "einseitig": oneway, "halte": [place[s] for s in stops],
            "plan": [plan[s] for s in stops], "zonen": [zone.get(s) for s in stops], "knicke": knicke, "tramhalte": beside, "buendel": bundles, "regiobuendel": regio_bundles, "strich": strand, "ohne": ohne,
            "linien": lines, "ziele": list(dest_ix), "strecken": list(way_ix), "kalender": list(cal_ix), "muster": out}
    text = json.dumps(data, ensure_ascii=False, separators=(",", ":"))
    (ROOT / "web/karte-daten.json").write_text(text, encoding="utf-8")
    import gzip
    print("nur eine Richtung:", oneway)
    print(len(times), "Fahrten,", len(out), "Muster,", len(stop_ix), "Halte,", len(way_ix), "Strecken,", len(cal_ix), "Kalender,",
          len(text.encode()) // 1024, "KB, gepackt", len(gzip.compress(text.encode())) // 1024, "KB")


if __name__ == "__main__":
    main()
