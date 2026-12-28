#!/usr/bin/env python3
"""Erzeugt web/karte-daten.json und web/karte-busse.json für die Fahrplankarte: S-Bahn, U-Bahn, Tram, Regionalzug,
Münchner Busse, Regionalbus, ExpressBus und Nachtbus aus den offenen Daten des MVV.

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
  umstieg  [[Halt, Halt], …]                               Fußweg zwischen Halten mit verschiedenem Namen
  tramhalte {"Tramlinie|Halt": [x, y]}                      Tramhalt neben dem Bahnhof
  zonen    [z, …]                                           Tarifzone je Halt: 0 = M, 0.5 = M/1, 1 = 1 …, null = außerhalb
  linien   [[Name, Art, Hintergrund, zweite Farbe, Schrift], …]   Art: 0 S, 1 U, 2 Tram, 3 Bus, 4 Regio, 5 ExpressBus, 6 Nachtbus
  strecken [[Halt, …], …]                                  Weg zwischen zwei Halten, samt durchfahrener Stationen
  muster   [[Linie, Ziel, [Halt, …], [Fahrzeit, Standzeit, Strecke, …], {Kalender: [Startzeiten, je Differenz zur vorigen]}, Bus: [Live-Knoten, Sekunden ab Start], S-Bahn und Regio: "Gleis|Gleis|…"], …]
  karte-busse.json hat dieselben Listen und zählt alle Nummern weiter, die Karte lädt sie erst mit der Bus- oder Nachtkarte.
  Dort steht bei Halten, die für eine ganze Gemeinde stehen, [Name, 1]
  kalender ["1011…", …]                                    ein Zeichen je Tag ab "von"
"""
import collections
import csv
import datetime
import heapq
import io
import json
import os
import math
import re
import sys
import zipfile
from pathlib import Path

# Mengen von Texten durchläuft Python jedes Mal in anderer Reihenfolge. Mit festem Startwert entsteht immer dieselbe Karte
if __name__ == "__main__" and os.environ.get("PYTHONHASHSEED") != "0":
    os.execve(sys.executable, [sys.executable, *sys.argv], {**os.environ, "PYTHONHASHSEED": "0"})

import karte_bus
import karte_plan
import ziele

BUS = (3, 5, 6, 8)                       # 8 Regional- und Stadtbus im Umland
ROOT = Path(__file__).resolve().parent.parent
DAYS = ("monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday")
BASE = {3: ("005262", "FFFFFF"), 5: ("2B8A7D", "FFFFFF"), 6: ("33468C", "FFFFFF"), 8: ("7B5EA7", "FFFFFF"), 0: ("408335", "FFFFFF"), 1: ("0065AE", "FFFFFF"), 2: ("D82020", "FFFFFF"), 4: ("36387D", "FFFFFF")}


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


OSTALLGAEU = ("de:09777:", "de:09762:")
GEMEINDEN = ("Aitrang Baisweil Bidingen Biessenhofen Buchloe Eggenthal Eisenberg Friesenried Füssen Germaringen Görisried Günzach Halblech Hopferau Irsee "
             "Jengen Kaltental Kaufbeuren Kraftisried Lamerdingen Lengenwang Marktoberdorf Mauerstetten Nesselwang Obergünzburg Oberostendorf Osterzell Pforzen "
             "Pfronten Rieden Ronsberg Roßhaupten Rückholz Ruderatshofen Schwangau Seeg Stöttwang Unterthingau Untrasried Waal Wald Westendorf").split() + [
             "Lechbruck am See", "Rettenbach am Auerberg", "Rieden am Forggensee", "Stötten am Auerberg"]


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
        if kind == "3":                    # Rufbusse (AST, FLEXlinie) nicht anzeigen (Wunsch des Nutzers), Verstärker (E) fehlen
            if re.fullmatch(r"X\d+", name):
                routes[r["route_id"]] = (name, 5)
            elif re.fullmatch(r"N\d+", name) and name != "N19":
                routes[r["route_id"]] = (name, 6)
            elif r["route_color"] == "000000" and re.fullmatch(r"[5-9]\d|1\d\d", name):
                routes[r["route_id"]] = (name, 3)
            elif re.fullmatch(r"\d+[A-Z]?", name) and "flex" not in r["route_id"].lower():
                routes[r["route_id"]] = (name, 8)
        else:
            routes[r["route_id"]] = (name, 4 if kind == "2" else 1 if kind == "1" else 0 if re.fullmatch(r"S\d+", name) else 2)
    trips, both = {}, collections.defaultdict(set)
    for r in rows("trips.txt"):
        if r["route_id"] in routes and "1" in cal[r["service_id"]]:
            both[routes[r["route_id"]]].add(r["direction_id"])
            trips[r["trip_id"]] = (routes[r["route_id"]], " ".join(r["trip_headsign"].split()), "".join(cal[r["service_id"]]))
    parent, place, platform = {}, {}, {}
    for r in rows("stops.txt"):
        # „Gleis 9 - Holzkirchner Flügelbf (Süd)“, „Gleis1“, „Gleis 3/4“ -> 9, 1, 3/4
        if m := re.match(r"Gleis ?(\d+[a-z]?(?:/\d+)?)", r["platform_code"]):
            platform[r["stop_id"]] = m[1]
        # Manchen Bahnsteigen fehlt der Verweis auf ihren Halt, dessen Kennung steckt in den ersten drei Teilen
        parent[r["stop_id"]] = r["parent_station"] or ":".join(r["stop_id"].split(":")[:3])
        place.setdefault(parent[r["stop_id"]], None)
        info = (re.sub(r" Gleis \d+$", "", r["stop_name"]), round(float(r["stop_lat"]) * 1e5), round(float(r["stop_lon"]) * 1e5))
        place[r["stop_id"]] = info
        if not place[parent[r["stop_id"]]]:
            place[parent[r["stop_id"]]] = info

    # Wendeschleife der Tram gehört zum Halt daneben, sonst lägen dort zwei Punkte versetzt übereinander
    main_id = {parent[x]: i[0] for x, i in place.items() if i and x in parent}
    loth = next((x for x, n in main_id.items() if n == "Hochschule München (Lothstr.)"), None)
    parent = {s: loth if loth and main_id.get(x) == "Hochschule München" else x for s, x in parent.items()}

    times, track = collections.defaultdict(list), {}        # track: geplantes Gleis von S-Bahn und Regio
    reader = csv.reader(io.TextIOWrapper(z.open("stop_times.txt"), "utf-8-sig"))
    head = next(reader)
    ti, ai, di, si, qi = (head.index(k) for k in ("trip_id", "arrival_time", "departure_time", "stop_id", "stop_sequence"))
    for r in reader:
        if r[ti] in trips:
            times[r[ti]].append((int(r[qi]), seconds(r[ai]), seconds(r[di]), parent[r[si]]))
            if trips[r[ti]][0][1] in (0, 4) and r[si] in platform:
                track[r[ti], int(r[qi])] = platform[r[si]]

    def dist(a, b):
        (_, la, lo), (_, lb, lp) = place[a], place[b]
        return math.hypot(la - lb, (lo - lp) * math.cos(la / 1e5 * math.pi / 180))

    for l in times.values():
        l.sort()
        l[:] = [x for i, x in enumerate(l) if not i or x[3] != l[i - 1][3]]
    # letzter Halt vor dem Zusammenfassen im Umland, für eindeutige Ziele
    end = {t: place[l[-1][3]][0] for t, l in times.items() if place.get(l[-1][3])}
    vague, ends = ziele.unclear({(trips[t][1], n) for t, n in end.items()}), collections.defaultdict(collections.Counter)

    # Live-Busse im Gerät: wenige Knoten, an deren Abfahrtslisten sich jede Fahrt erkennen lässt. Je Fahrt der wichtigste Knoten auf
    # ihrem Weg und die Abfahrt dort. Vor dem Zusammenfassen im Umland, denn gefragt wird nach echten Halten
    node_at, nodes = {}, []
    open_trips = {}
    for t, l in times.items():
        if trips[t][0][1] in BUS:
            stops_ = {}
            for _, _, dep, x in l[:-1]:
                if re.fullmatch(r"de:\d+:\d+", x):
                    stops_.setdefault(x, dep)
            open_trips[t] = stops_, (l[-1][1] - l[0][2]) * trips[t][2].count("1")
    for modes, share in ((3, 5, 6), .998), ((8,), .99):
        rest = {t: v for t, v in open_trips.items() if trips[t][0][1] in modes and t not in node_at}
        total = sum(w for _, w in rest.values())
        for x in list(nodes):
            for t in [t for t, (st, _) in rest.items() if x in st]:
                node_at[t] = nodes.index(x), rest.pop(t)[0][x]
        weight, passing = collections.Counter(), collections.defaultdict(set)
        for t, (st, w) in rest.items():
            for x in st:
                weight[x] += w
                passing[x].add(t)
        while rest and sum(w for _, w in rest.values()) > (1 - share) * total:
            x = min(weight, key=lambda k: (-weight[k], k))
            if weight[x] <= 0:
                break
            nodes.append(x)
            for t in passing[x] & rest.keys():
                st, w = rest.pop(t)
                node_at[t] = len(nodes) - 1, st[x]
                for y in st:
                    weight[y] -= w
        print("Live-Knoten bis Busart", modes, len(nodes), "ohne Knoten:", len(rest), "Fahrten")

    # Umland: für ExpressBus und Regionalbus ein Punkt je Gemeinde, bei Gemeinden mit Bahnhof der nächste Bahnhof. Halte,
    # an denen Münchner Busse halten, und alle in München bleiben einzeln. Fahrten innerhalb einer Gemeinde entfallen
    pos, bends, tram, static = karte_plan.layout()
    town, by_name = {}, collections.defaultdict(list)
    with open(sys.argv[2], encoding="utf-8-sig") as f:
        for r in csv.DictReader(f, delimiter=";"):
            town[r["Globale ID"]] = r["Gemeindegebiet"]
            by_name[r["Name mit Ort"]].append(r["Globale ID"])
    # Ostallgäu und Kaufbeuren (im MVV seit 1.1.2027) stehen noch nicht in der Haltestellenliste: jeder Halt gehört zur nächsten Gemeinde
    found = {}
    for x, (name, *_) in list(place.items()):
        if x.startswith(OSTALLGAEU):
            g = town.get(x) or next((g for g in sorted(GEMEINDEN, key=len, reverse=True) if re.match(re.escape(g) + r"([-, (]|$)", name)), None)
            if g:
                found.setdefault(g, []).append(x)
    centers_oal = [(g, x) for g, l in found.items() for x in l if place[x]]
    for x in list(place):
        if x.startswith(OSTALLGAEU) and x not in town and place[x] and centers_oal:
            town[x] = min(centers_oal, key=lambda c: dist(x, c[1]))[0]
    print("Ostallgäu: Gemeinden ohne eigenen Halt:", sorted(set(GEMEINDEN) - set(found)))
    known = [x for x in town if place.get(x)]
    box = collections.defaultdict(list)
    for x in known:
        box[place[x][1] // 3000, place[x][2] // 3000].append(x)

    def town_of(x):
        if x not in town:                   # fehlt in der Liste: wie der nächste bekannte Halt, weit draußen der Ort vor dem Komma
            i, j = place[x][1] // 3000, place[x][2] // 3000
            near = [y for a in (-1, 0, 1) for b in (-1, 0, 1) for y in box[i + a, j + b]]
            town[x] = town[min(near, key=lambda y: dist(x, y))] if near else re.split(r",| \(", place[x][0])[0]
        # gleichnamige Gemeinden (Emmering, Altenstadt) an ihrer Entfernung unterscheiden
        if x not in split:
            n = town[x]
            same = next((i for i, c in enumerate(centers[n]) if dist(x, c) < 16000), None) if n != "München" else 0
            if same is None:
                same = len(centers[n])
                centers[n].append(x)
            split[x] = n + "#" * same
        return split[x]
    split, centers = {}, collections.defaultdict(list)
    mode_of = lambda t: trips[t][0][1]
    single = {x for t, l in times.items() if mode_of(t) in (3, 6) for *_, x in l}
    on_rail = {x for t, l in times.items() if mode_of(t) in (0, 1, 2, 4) for *_, x in l}
    # Halte der Strecken ohne Fahrten: Bei gleichen Namen (St. Alban) zählt der, der den Nachbarn auf der Strecke am nächsten ist
    planned = {}
    for _, l in static:
        sure = [by_name[n][0] for n in l if len(by_name[n]) == 1 and place.get(by_name[n][0])]
        for n in l:
            c = [x for x in by_name[n] if place.get(x)]
            near = {x: sorted(dist(x, y) for y in sure if y != x)[:2] for x in c}
            c = [x for x in c if not near[x] or near[x][0] < 15000]
            if c:
                planned[n] = min(c, key=lambda x: near[x])
    stations = collections.defaultdict(set)
    for x in on_rail | set(planned.values()):
        stations[town_of(x)].add(x)
    freq = collections.Counter(x for t, l in times.items() if mode_of(t) in (5, 8) for *_, x in l)
    main_stop = {}
    for x, n in freq.most_common():
        main_stop.setdefault(town_of(x), x)
    joined = {}
    for x in freq:
        g = town_of(x)
        # Halte der Stadtbusse außerhalb Münchens (Dachau, Karlsfeld) behalten nur diese; Express- und Regionalbusse halten auch dort nur einmal je Ort
        if x in on_rail or g in ("München", ""):
            joined[x] = x
        elif stations[g]:
            joined[x] = min(stations[g], key=lambda y: dist(x, y))
        else:
            joined[x] = "ort:" + g
            place["ort:" + g] = (g.rstrip("#"), *place[main_stop[g]][1:])
    gone = 0
    for t in list(times):
        if mode_of(t) in (5, 8):
            short = []
            for q, arr, dep, x in times[t]:
                if short and short[-1][3] == joined[x]:
                    short[-1] = (*short[-1][:2], dep, joined[x])
                else:
                    short.append((q, arr, dep, joined[x]))
            times[t] = short
            if len(short) < 2:
                del times[t]
                gone += 1
    print("Umland:", len({x for x in joined.values() if x[:4] == "ort:"}), "Orte ohne Bahnhof, Fahrten innerhalb einer Gemeinde:", gone)

    # Netz aus allen Abschnitten. Schienen von S-Bahn und Regio gehören zusammen
    group = lambda mode: 0 if mode == 4 else 3 if mode > 4 else mode
    net = collections.defaultdict(lambda: collections.defaultdict(set))
    for t, l in times.items():
        for (_, _, _, a), (_, _, _, b) in zip(l, l[1:]):
            net[group(trips[t][0][1])][a].add(b)
            net[group(trips[t][0][1])][b].add(a)

    NORTH = {"Moosach", "München Hbf"}, {"Feldmoching", "München Hbf"}      # RB33 und RE25 fahren über Laim

    def bus_way(a, b, more):
        limit, best, queue = dist(a, b) * more + 30, set(), [(0, 0, a, (a,))]
        while queue:
            cost, length, x, path = heapq.heappop(queue)
            if x == b:
                return path
            if x in best:
                continue
            best.add(x)
            for y in net[3][x]:
                d = dist(x, y)
                if y not in best and length + d + dist(y, b) <= limit:
                    heapq.heappush(queue, (cost + d ** 1.6, length + d, y, path + (y,)))
        return a, b

    def way(g, a, b):
        """Fährt ein Zug durch, verläuft sein Weg über die Stationen dazwischen statt geradeaus. Viele kurze Abschnitte
        sind dabei günstiger als ein langer, der Umweg darf höchstens 30 % betragen
        (Hauptbahnhof–Dachau führt über Laim)."""
        if g >= 3:                          # Bus, der Halte auslässt; ExpressBus darf dafür weiter vom geraden Weg abweichen
            return bus_way(a, b, 1.3 if g == 5 else 1.12)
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
        ends[line, dest, tuple(x[3] for x in l)][end.get(t, "")] += 1
        legs = []
        for (_, _, dep, a), (_, arr, dep2, b) in zip(l, l[1:]):
            k = (5 if line[1] == 5 else group(line[1]), a, b)
            if k not in cache:
                cache[k] = way(*k)
            legs += [max(0, arr - dep), max(0, dep2 - arr), cache[k]]
        live = (node_at[t][0], node_at[t][1] - start) if t in node_at else ()
        if line[1] in (0, 4) and any((t, x[0]) in track for x in l):
            live = "|".join(track.get((t, x[0]), "") for x in l)
        pattern[line, dest or place[l[-1][3]][0], tuple(x[3] for x in l), tuple(legs), live][days].add(start)
    tint, out, extra = colors(), [], {}
    for (line, dest, stops, legs, live), starts in sorted(pattern.items(), key=lambda p: (p[0][0][1] in BUS, p[0][0][1], p[0][0][0], p[0][1], -len(p[0][2]))):
        if line[1] in BUS and not extra:    # Halte der Strecken ohne Fahrten gehören zu den Schienen, also vor die Bushalte
            have = {place[x][0] for x in stop_ix}
            for n in dict.fromkeys(n for _, l in static for n in l):
                if n not in have:
                    extra[n] = planned.get(n, "plan:" + n)
                    place[extra[n]] = (n, *place[extra[n]][1:]) if extra[n] in place else (n, 0, 0)
                    ix(stop_ix, extra[n])
        packed = {}
        for days, s in starts.items():
            s = sorted(s)
            packed[ix(cal_ix, days)] = [b - a for a, b in zip([0] + s, s)]
        flat = [v if i % 3 < 2 else ix(way_ix, tuple(ix(stop_ix, x) for x in v)) for i, v in enumerate(legs)]
        # „Hauptbahnhof“ oder „Rathaus“ allein sagt nichts: dann das Ziel nach dem letzten Halt nennen (Würzburg Hbf)
        if dest in vague and ends[line, dest, stops]:
            dest = ziele.clear(dest, ends[line, dest, stops].most_common(1)[0][0], vague)
        dest = re.sub(r" Gl\. ?[\d/-]+$", "", dest)               # „München Hbf Gl. 5-10“
        out.append([ix(line_ix, line), ix(dest_ix, dest), [ix(stop_ix, x) for x in stops], flat, packed, *([live] if live else [])])
    # Lücke in den Daten: S-, U- oder Trambahn, die nur in einer Richtung fährt (Dezember 2026: S5)
    oneway = sorted(n for (n, m), d in both.items() if m < 3 and len(d) < 2)
    stops = list(stop_ix)
    zone = {}
    with open(sys.argv[2], encoding="utf-8-sig") as f:
        for r in csv.DictReader(f, delimiter=";"):
            v = [0 if x == "M" else int(x) for x in r["Tarifzone TSR"].split("/") if x == "M" or x.isdigit()]
            if v:
                zone[r["Globale ID"]] = sum(v) / len(v)
    zone.update({x: zone[main_stop[x[4:]]] for x in stops if x[:4] == "ort:" and main_stop[x[4:]] in zone})
    print("S/U ohne Tarifzone:", sorted({place[x][0] for t, l in times.items() if trips[t][0][1] < 2 for *_, x in l if x not in zone}))
    geo = {s: ((place[s][2] / 1e5 - 11.57763) * 74290, (48.13641 - place[s][1] / 1e5) * 111320) for s in stops if place[s][1]}
    at = collections.defaultdict(list)                     # Name -> Halte. Gleichnamige gibt es auch anderswo
    rail = {x for t, l in times.items() if trips[t][0][1] in (0, 1, 2, 4) for *_, x in l} | set(extra.values())
    for x in stops:
        if x in rail:
            at[place[x][0]].append(x)
    missing = sorted(set(at) - set(pos)), sorted(set(pos) - set(at))
    print("Ohne Platz im Plan:", missing[0], "· im Plan, aber ohne Halt:", missing[1])
    fixed = {s: pos[n] for n, l in at.items() if n in pos for s in l}
    plan = {**karte_plan.place_rest(geo, fixed), **fixed}
    ways = collections.Counter()
    for (line, _, _, legs, _), starts in pattern.items():
        if line[1] in BUS:
            n = sum(len(v) for v in starts.values())
            path = [legs[2][0]]
            for w in legs[2::3]:
                path += w[1:]
            ways[tuple(path)] += n
    placed, bus_bends = karte_bus.layout(ways, plan, {s: plan[s] for s in stops if s in rail}, geo, karte_plan.ISAR)
    plan = {s: placed.get(s, plan[s]) for s in stops}
    # Strecken ohne Fahrten: ihre Halte kommen hinten dazu
    zones_by_name = {}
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
    for n, x in extra.items():
        if n in zones_by_name:
            zone[x] = zones_by_name[n]
    ohne = [[lines_, [stop_ix[at[n][0]] for n in names_]] for lines_, names_ in static]
    print("Halte ohne Fahrten und ohne Zone:", [n for n in extra if n not in zones_by_name])
    knicke = {}
    # Tram je Linie, Nachtlinien fahren wie die Taglinie. Schlüssel: "" für S, U und Regio, sonst Nummer der Linie
    def line_ids(name):
        return [""] if not name else [i for (n, m), i in line_ix.items() if m == 2 and n.lstrip("N") == name or m == 1 and n == name]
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
    names = {n: i for (n, m), i in line_ix.items() if m < 3}          # Busse im Umland heißen teils wie Trams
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
            "plan": [plan[s] for s in stops], "zonen": [zone.get(s) for s in stops], "knicke": knicke, "tramhalte": beside, "buendel": bundles, "regiobuendel": regio_bundles, "strich": strand, "ohne": ohne, "umstieg": [[stop_ix[at[a][0]], stop_ix[at[b][0]]] for a, b in karte_plan.UMSTIEG],
            "linien": lines, "ziele": list(dest_ix), "strecken": list(way_ix), "kalender": list(cal_ix), "muster": out}
    # Busse in eine zweite Datei: gleiche Nummern, die Karte hängt sie beim Öffnen der Buskarte an
    bus_lines = {i for (_, m), i in line_ix.items() if m in BUS}
    rail_out = [m for m in out if m[0] not in bus_lines]
    top = lambda values: max(values) + 1
    cut = {"linien": min(bus_lines), "ziele": top(m[1] for m in rail_out), "strecken": top(x for m in rail_out for x in m[3][2::3]),
           "kalender": top(c for m in rail_out for c in m[4])}
    cut["halte"] = top(x for w in data["strecken"][:cut["strecken"]] for x in w)
    cut["halte"] = max(cut["halte"], top(x for _, l in ohne for x in l))
    bus = {k: data[k][n:] for k, n in cut.items()}
    bus["plan"], bus["zonen"] = data["plan"][cut["halte"]:], data["zonen"][cut["halte"]:]
    bus["halte"] = [[h[0], 1] if s[:4] == "ort:" else [h[0]] for h, s in zip(bus["halte"], stops[cut["halte"]:])]
    bus["muster"] = out[len(rail_out):]
    bus["knicke"] = {k: v for k, v in knicke.items() if k[0] == "B"}
    bus["ab"] = cut["halte"]
    bus["knoten"] = nodes
    data.update({k: data[k][:n] for k, n in cut.items()})
    data["plan"], data["zonen"] = data["plan"][:cut["halte"]], data["zonen"][:cut["halte"]]
    data["muster"], data["knicke"] = rail_out, {k: v for k, v in knicke.items() if k[0] != "B"}
    import gzip
    for name, d in ("karte-daten", data), ("karte-busse", bus):
        text = json.dumps(d, ensure_ascii=False, separators=(",", ":"))
        (ROOT / f"web/{name}.json").write_text(text, encoding="utf-8")
        print(name, len(d["muster"]), "Muster,", len(d["halte"]), "Halte,", len(d["linien"]), "Linien,", len(text.encode()) // 1024, "KB, gepackt",
              len(gzip.compress(text.encode())) // 1024, "KB")
    print("nur eine Richtung:", oneway)

if __name__ == "__main__":
    main()
