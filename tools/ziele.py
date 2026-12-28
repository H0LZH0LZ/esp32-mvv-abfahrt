"""Eindeutige Fahrtziele. Im Fahrplan des MVV steht als Ziel oft nur „Hauptbahnhof“, „Rathaus“ oder „Schule“: Das kann Regensburg, Landshut
oder Passau sein. Dann gilt der Name des letzten Halts, der den Ort nennt. Genutzt von make_demo_stops.py und make_map.py."""
import collections
import re

IMMER = {"hauptbahnhof", "hbf", "bahnhof", "bf", "zob", "bahnhof/zob", "busbahnhof", "schule", "rathaus", "friedhof", "klinikum", "krankenhaus", "ortsmitte"}


def plain(name):
    """Ohne Gleis und Zusatz: „Salzburg Hbf Gleis 5“ -> „Salzburg Hbf“"""
    return re.sub(r"\s+(Gleis|Gl\.|Bstg\.|Pos\.|Steig) ?\d.*$", "", name).strip()


def unclear(pairs):
    """pairs: (Ziel, Name des letzten Halts). Liefert die Ziele, die in mehreren Orten vorkommen oder für sich allein nichts sagen"""
    towns = collections.defaultdict(set)
    for dest, last in pairs:
        town, comma, name = plain(last).partition(", ")
        if comma and (name == dest or name.startswith((dest + " ", dest + "("))):
            towns[dest].add(town)
    return {d for d, t in towns.items() if len(t) > 1} | {d for d, _ in pairs if d.lower() in IMMER}


def clear(dest, last, vague):
    return plain(last) if dest in vague and last else dest
