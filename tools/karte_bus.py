"""Ordnet die Busnetze für die Fahrplankarte an: Linien laufen nur waagerecht, senkrecht oder in 45 Grad.

Bahnhöfe und Tramhalte liegen fest (karte_plan.py). Vom Busnetz zählen zuerst nur die Knoten, an denen sich Wege
verzweigen oder enden. Sie rücken so lange auf bessere Plätze, bis sich nichts mehr verbessert: wenige Knicke, keine
spitzen Winkel, nah an der ungefähren Lage, jeder auf seiner Seite der Isar. Die Halte dazwischen verteilen sich
gleichmäßig auf den Weg, der höchstens einen Knick hat."""
import collections
import math

# Lage der Isar in Metern um den Marienplatz (Osten, Süden), grob, nur um die Ufer zu unterscheiden
ISAR = [(18000, -31000), (13300, -28700), (8300, -13200), (6500, -9900), (4300, -6500), (3800, -5300), (2650, -2900),
        (1650, -1550), (1400, -650), (1130, -60), (560, 500), (180, 830), (-120, 1100), (-870, 1700), (-1600, 2850), (-2200, 3950),
        (-2150, 5400), (-2760, 6900), (-4300, 10400), (-7600, 16800), (-9100, 20200)]
DIRS = [(1, 0), (0, 1), (.70710678, .70710678), (.70710678, -.70710678)]


def side(p, line):
    """Abstand zur Linie, links und rechts mit verschiedenem Vorzeichen"""
    best, s = 1e18, 1
    for a, b in zip(line, line[1:]):
        ux, uy, vx, vy = b[0] - a[0], b[1] - a[1], p[0] - a[0], p[1] - a[1]
        t = max(0, min(1, (vx * ux + vy * uy) / (ux * ux + uy * uy)))
        d = math.hypot(vx - ux * t, vy - uy * t)
        if d < best:
            best, s = d, 1 if ux * vy - uy * vx > 0 else -1
    return best * s


def elbow(a, b, both=False):
    dx, dy = b[0] - a[0], b[1] - a[1]
    m = min(abs(dx), abs(dy))
    # Zwischen zwei fest liegenden Bahnhöfen (both) mit winzigem Versatz auf langer Strecke: gerade durch. Unter 3 Grad fällt nicht auf, eine Stufe schon
    tiny = max(.02, min(.2, .05 * max(abs(dx), abs(dy)))) if both else .02
    if m < tiny or abs(abs(dx) - abs(dy)) < tiny:
        return ((a, b),)
    sx, sy = math.copysign(m, dx), math.copysign(m, dy)
    return (a, (a[0] + sx, a[1] + sy), b), (a, (b[0] - sx, b[1] - sy), b)


def unit(a, b):
    d = math.hypot(b[0] - a[0], b[1] - a[1]) or 1
    return (b[0] - a[0]) / d, (b[1] - a[1]) / d


STUFE = 3


def layout(ways, warp, fixed, geo, river):
    """ways: {(Halt, …): Zahl der Fahrten}; warp: ungefähre Lage im Plan; fixed: feste Halte; geo: Lage in Metern;
    river: Isar im Plan. Ergibt ({Halt: (x, y)}, {(Halt, Halt): [Knick]})"""
    near, through = collections.defaultdict(set), collections.Counter()
    for w, n in ways.items():
        for a, b in zip(w, w[1:]):
            near[a].add(b)
            near[b].add(a)
        for a, v, b in zip(w, w[1:], w[2:]):
            if a != b:
                through[v, min(a, b), max(a, b)] += n
    node = {s for s in near if s in fixed or len(near[s]) != 2}
    seen, chains = set(), []

    def far(stops):
        """Halt, der am weitesten von der direkten Verbindung liegt"""
        a, b = warp[stops[0]], warp[stops[-1]]
        L = math.dist(a, b) ** 2 or 1

        def off(p):
            t = max(0, min(1, ((p[0] - a[0]) * (b[0] - a[0]) + (p[1] - a[1]) * (b[1] - a[1])) / L))
            return math.dist(p, (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t))
        k = max(range(1, len(stops) - 1), key=lambda i: off(warp[stops[i]]))
        return k, off(warp[stops[k]])

    def add(stops, force=False):
        if len(stops) > 2:
            k, d = far(stops)
            if force or stops[0] == stops[-1] or d > max(1.1, .3 * math.dist(warp[stops[0]], warp[stops[-1]])):
                node.add(stops[k])
                add(stops[:k + 1])
                add(stops[k:])
                return
        chains.append(stops)

    for s in list(node):
        for t in near[s]:
            if (s, t) in seen:
                continue
            c = [s, t]
            while c[-1] not in node:
                c.append(next(x for x in near[c[-1]] if x != c[-2]))
            seen |= {(c[0], c[1]), (c[-1], c[-2])}
            add(c)
    for s in near:                                          # reine Ringlinien ohne Knoten
        if s not in node and not any(s in c for c in chains):
            c = [s, next(iter(near[s]))]
            while c[-1] != s:
                c.append(next(x for x in near[c[-1]] if x != c[-2]))
            node.add(s)
            add(c)
    ends = collections.defaultdict(list)                     # zwei Wege zwischen denselben Knoten: einen teilen
    for c in chains:
        ends[frozenset((c[0], c[-1]))].append(c)
    chains = []
    for l in ends.values():
        l.sort(key=len)
        chains.append(l[0])
        for c in l[1:]:
            add(c, len(c) > 2)

    snap = lambda p: (round(p[0] * 2) / 2, round(p[1] * 2) / 2)
    pos = {s: fixed.get(s) or snap(warp[s]) for s in node}
    at = collections.defaultdict(list)
    for i, c in enumerate(chains):
        at[c[0]].append(i)
        at[c[-1]].append(i)
    want = {s: side(geo[s], ISAR) for s in node if s not in fixed}
    want = {s: d for s, d in want.items() if 150 < abs(d) < 9000}
    grid = collections.defaultdict(set)
    cell = lambda p: (int(p[0] // 1), int(p[1] // 1))
    for s, p in pos.items():
        grid[cell(p)].add(s)
    for s, p in fixed.items():
        if s not in pos:
            grid[cell(p)].add(s)
            pos[s] = p
    pair = {}                                               # wie viele Fahrten von einem Weg zum anderen durchlaufen
    for v in node:
        l = at[v]
        nb = [chains[i][1] if chains[i][0] == v else chains[i][-2] for i in l]
        for x in range(len(l)):
            for y in range(x):
                pair[v, l[x], l[y]] = pair[v, l[y], l[x]] = through[v, min(nb[x], nb[y]), max(nb[x], nb[y])]
    route = {}

    # Belegte Geraden: Richtung und Abstand -> Abschnitte der Wege, damit sich fremde Linien nicht überdecken
    taken = collections.defaultdict(dict)

    def spans(path):
        for a, b in zip(path, path[1:]):
            dx, dy = b[0] - a[0], b[1] - a[1]
            if abs(dx) + abs(dy) < .3:
                continue
            if abs(dy) < .02:
                yield 0, a[1], min(a[0], b[0]), max(a[0], b[0])
            elif abs(dx) < .02:
                yield 1, a[0], min(a[1], b[1]), max(a[1], b[1])
            elif dx * dy > 0:
                yield 2, (a[1] - a[0]) * .7071, min(a[0], b[0]) * 1.4142, max(a[0], b[0]) * 1.4142
            else:
                yield 3, (a[1] + a[0]) * .7071, min(a[0], b[0]) * 1.4142, max(a[0], b[0]) * 1.4142

    def occupy(i, path):
        for key in used.pop(i, ()):
            taken[key].pop(i, None)
        keys = []
        for d, off, lo, hi in spans(path):
            key = d, round(off * 4)
            taken[key].setdefault(i, []).append((off, lo, hi))
            keys.append(key)
        used[i] = keys
    used = {}

    def overlap(i, path):
        cost = 0
        for d, off, lo, hi in spans(path):
            for q in (-1, 0, 1):
                for j, l in taken.get((d, round(off * 4) + q), {}).items():
                    if j != i:
                        for o, a, b in l:
                            w = min(hi, b) - max(lo, a)
                            if abs(o - off) < .2 and w > .15:
                                cost += 1.2 + min(w, 3)
        return cost

    def bend_cost(path, c):
        n = len(c) - 1
        L = sum(math.dist(a, b) for a, b in zip(path, path[1:]))
        cost = .7 * (len(path) - 2) + .06 * L
        if L < .4 * n:
            cost += 5 * (.4 * n - L) / n + (3 if L < .15 * n else 0)
        if len(path) == 3 and min(math.dist(path[0], path[1]), math.dist(path[1], path[2])) < .35:
            # winzige Stufe: Die Linie läuft um einen Hauch versetzt weiter
            cost += STUFE if min(abs(path[0][0] - path[2][0]), abs(path[0][1] - path[2][1])) < .25 else .6
        if n > 1:
            s = 0
            for h in c[1:-1]:
                p, best = warp[h], 1e9
                for a, b in zip(path, path[1:]):
                    ux, uy = b[0] - a[0], b[1] - a[1]
                    t = max(0, min(1, ((p[0] - a[0]) * ux + (p[1] - a[1]) * uy) / (ux * ux + uy * uy or 1)))
                    best = min(best, (p[0] - a[0] - ux * t) ** 2 + (p[1] - a[1] - uy * t) ** 2)
                s += min(best, 6)
            cost += .5 * s / (n - 1)
        return cost

    def turn(v, i, d, j, e):
        cos = d[0] * e[0] + d[1] * e[1]
        run = pair[v, i, j]
        if cos > .95:
            return 9 if run else 5
        if not run:
            return .4 if cos > .5 else 0
        return 5 if cos > .5 else 1.3 if cos > -.3 else .45 if cos > -.95 else 0

    def out(i, v):
        p = route[i]
        return unit(p[0], p[1]) if chains[i][0] == v else unit(p[-1], p[-2])

    def choose(v, p):
        """Beste Wege aller Ketten an v, wenn v auf p liegt"""
        total, dirs, new = 0, [], {}
        for i in at[v]:
            c = chains[i]
            first = c[0] == v
            o = c[-1] if first else c[0]
            best = None
            both = v in fixed and o in fixed
            for path in elbow(p, pos[o], both) if first else elbow(pos[o], p, both):
                k = bend_cost(path, c) + overlap(i, path)
                d, e = (unit(path[0], path[1]), unit(path[-1], path[-2])) if first else (unit(path[-1], path[-2]), unit(path[0], path[1]))
                for j, f in dirs:
                    k += turn(v, i, d, j, f)
                for j in at[o]:
                    if j != i and j in route and j not in new:
                        k += turn(o, i, e, j, out(j, o))
                if best is None or k < best[0]:
                    best = k, path, d
            total += best[0]
            dirs.append((i, best[2]))
            new[i] = best[1]
        return total, new

    def stay(v, p):
        q = warp[v]
        d = math.dist(p, q)
        cost = .35 * d * d if d < 2 else 1.4 * d
        for x in (-1, 0, 1):
            for y in (-1, 0, 1):
                for s in grid.get((cell(p)[0] + x, cell(p)[1] + y), ()):
                    if s != v:
                        e = math.dist(p, pos[s])
                        if e < .45:
                            cost += 3 + 6 * (.45 - e)
        if v in want:
            e = side(p, river)
            if e * want[v] < 0:
                cost += 6 + abs(e)
            elif abs(e) < .45:
                cost += 2
        return cost

    for v in node:
        _, new = choose(v, pos[v])
        route.update(new)
        for i, path in new.items():
            occupy(i, path)
    todo, rounds = {v for v in node if v not in fixed}, 0
    while todo and rounds < 14:
        rounds += 1
        nxt = set()
        for v in sorted(todo, key=lambda s: -len(at[s])):
            p0 = pos[v]
            cand = {p0, snap(warp[v])} | {(snap(p0)[0] + x / 2, snap(p0)[1] + y / 2) for x in (-2, -1, 0, 1, 2) for y in (-2, -1, 0, 1, 2)}
            nb = list({pos[chains[i][-1] if chains[i][0] == v else chains[i][0]] for i in at[v]})
            for x in range(len(nb)):                         # Schnittpunkte der geraden und schrägen Linien durch die Nachbarn
                for y in range(x):
                    for a in DIRS:
                        for b in DIRS:
                            det = a[0] * b[1] - a[1] * b[0]
                            if abs(det) < .1:
                                continue
                            ux, uy = nb[y][0] - nb[x][0], nb[y][1] - nb[x][1]
                            t = (ux * b[1] - uy * b[0]) / det
                            c = (round(nb[x][0] + a[0] * t, 3), round(nb[x][1] + a[1] * t, 3))
                            if math.dist(c, warp[v]) < 2.2:
                                cand.add(c)
            best = None
            for c in cand:
                k = stay(v, c)
                if best and k >= best[0]:
                    continue
                g, new = choose(v, c)
                if best is None or k + g < best[0] - (1e-6 if c == p0 else 0):
                    best = k + g, c, new
            here = stay(v, p0) + choose(v, p0)[0]
            if best[0] < here - .05:
                grid[cell(p0)].discard(v)
                pos[v] = best[1]
                grid[cell(best[1])].add(v)
                route.update(best[2])
                for i, path in best[2].items():
                    occupy(i, path)
                for i in at[v]:
                    o = chains[i][-1] if chains[i][0] == v else chains[i][0]
                    if o not in fixed:
                        nxt.add(o)
                nxt.add(v)
            else:
                new = choose(v, p0)[1]
                route.update(new)
                for i, path in new.items():
                    occupy(i, path)
        todo = nxt
        print(f"  Busse anordnen, Runde {rounds}: {len(nxt)} in Bewegung", flush=True)
    bends = {}
    for i, c in enumerate(chains):
        path, n = route[i], len(c) - 1
        lens = [0]
        for a, b in zip(path, path[1:]):
            lens.append(lens[-1] + math.dist(a, b))
        spots = [lens[-1] * k / n for k in range(n + 1)]
        # Liegt ein Halt fast am Knick, rückt er genau darauf. Sonst bliebe dazwischen ein winziges Stück, und der Bogen bekäme eine Delle
        if len(path) == 3 and n > 1:
            k = min(range(1, n), key=lambda k: abs(spots[k] - lens[1]))
            if abs(spots[k] - lens[1]) < min(.36, .45 * lens[-1] / n):
                spots[k] = lens[1]
        for k in range(1, n):
            m = max(j for j in range(len(lens) - 1) if lens[j] <= spots[k])
            f = (spots[k] - lens[m]) / ((lens[m + 1] - lens[m]) or 1)
            pos[c[k]] = tuple(round(path[m][x] + (path[m + 1][x] - path[m][x]) * f, 3) for x in (0, 1))
        if len(path) == 3:
            for k in range(n):
                if spots[k] + 1e-6 < lens[1] < spots[k + 1] - 1e-6:
                    bends[c[k], c[k + 1]] = [tuple(round(x, 3) for x in path[1])]
    print("  Knoten:", len(node), "Wege:", len(chains), "Halte:", len(near))
    return {s: pos[s] for s in near}, bends
