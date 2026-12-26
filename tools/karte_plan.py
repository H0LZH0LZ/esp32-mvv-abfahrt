"""Streckenplan der Fahrplankarte: eigenes, vereinfachtes Netz in 45-Grad-Winkeln, nicht vom Plan des MVV übernommen.

Je Kette Stationen in Fahrtrichtung. Mit Koordinaten steht eine Station fest, ohne wird sie gleichmäßig auf dem Weg
zwischen den festen verteilt; "." ist ein Knick ohne Halt. x nach rechts, y nach unten, Marienplatz ist (0, 0),
der Abstand auf der Stammstrecke ist 2. Halte ohne Platz (Tram, fernere Bahnhöfe) schiebt place_rest() dazu.
"""
import math

CHAINS = """
Pasing -16 0; Laim -12 0; Hirschgarten; Donnersbergerbrücke -8 0; Hackerbrücke; München Hbf -4 0; Karlsplatz (Stachus) -2 0; Marienplatz 0 0; Isartor 2 0; Rosenheimer Platz 4 0; Ostbahnhof 6 0; Leuchtenbergring 8.5 0; Berg am Laim 11 0
Laim -12 0; . -12 -8; Moosach -14 -10; Fasanerie; Feldmoching -14 -18; Oberschleißheim -14 -22; Unterschleißheim; Lohhof; Eching; . -6 -30; Neufahrn -4 -30; Flughafen, Besucherpark 13 -30; Flughafen München 17 -30
Neufahrn -4 -30; Pulling -2 -32; Freising 0 -34; Marzling; Langenbach; Moosburg 6 -40
Laim -12 0; Obermenzing -16 -4; . -18 -6; Untermenzing -18 -7; Allach -18 -10; Karlsfeld -18 -14; Dachau Bahnhof -18 -18; Hebertshausen; Röhrmoos; Vierkirchen-Esterhofen; Petershausen -18 -32
Dachau Bahnhof -18 -18; Dachau Stadt; Bachern; Schwabhausen; Niederroth; Markt Indersdorf; Arnbach; Erdweg; Kleinberghofen; Altomünster -36 -36
Pasing -16 0; . -17 -1; Langwied -19 -3; Lochhausen; Gröbenzell; Olching; Esting; Gernlinden; Maisach; Malching; Mammendorf -35 -19
Pasing -16 0; Leienfelsstraße; Aubing; Puchheim; Eichenau; Fürstenfeldbruck; Buchenau -36 0; . -40 0; . -43 3; Schöngeising; Grafrath; Türkenfeld; Geltendorf -43 20
Pasing -16 0; Westkreuz -18 2; Neuaubing -21 2; Freiham; Harthaus; Germering, Germering-Unterpfaffenhofen; Geisenbrunn -33 2; . -34 3; Gilching-Argelsried -36 5; . -38 7; Neugilching -38 8; Weßling; Steinebach; Seefeld-Hechendorf; Herrsching -38 20
Westkreuz -18 2; . -25 9; Lochham -25 10; Gräfelfing; Planegg; Stockdorf; Gauting; Starnberg Nord; Starnberg; Possenhofen; Feldafing; Tutzing -25 37
Pasing -16 0; . -14.7 1.3; . -14 2; . -12 2; Heimeranplatz -10 4
Donnersbergerbrücke -8 0; . -10 2; Heimeranplatz -10 4; Harras -10 9; Mittersendling -10 11; Siemenswerke -10 13; Solln -10 18; Großhesselohe, Isartalbahnhof; Pullach; Höllriegelskreuth; Buchenhain; Baierbrunn; Hohenschäftlarn; Ebenhausen-Schäftlarn; Icking; Wolfratshausen -10 40
Leuchtenbergring 8.5 0; . 11 -2.5; Daglfing 11 -5; Englschalking; Johanneskirchen; Unterföhring; Ismaning 11 -17; Hallbergmoos 11 -24; . 11 -28; Flughafen, Besucherpark 13 -30
Berg am Laim 11 0; . 15 -4; Riem 17 -4; Feldkirchen; Heimstetten; Grub; Poing; . 30 -4; Markt Schwaben 32 -6; Ottenhofen; St. Koloman; Aufhausen; Altenerding; Erding 32 -21
Berg am Laim 11 0; . 15 0; Trudering 18 3; Gronsdorf; Haar; Vaterstetten; Baldham; Zorneding; Eglharting; Kirchseeon; Grafing-Bahnhof 36 21; Grafing Stadt 39 21; Ebersberg 42 21
Ostbahnhof 6 0; . 7 1; . 8 2; St.-Martin-Straße 8 5; Giesing 8 8; . 8 10; Perlach 11 13; . 13 15; Neuperlach Süd 14 16; Neubiberg; Ottobrunn; Hohenbrunn; Wächterhof; Höhenkirchen-Siegertsbrunn; Dürrnhaar; Aying; Peiß; Großhelfendorf; Kreuzstraße 14 38
Giesing 8 8; . 8 10; Fasangarten 8 12; Fasanenpark; Unterhaching; Taufkirchen; Furth; Deisenhofen; Sauerlach; Otterfing; Holzkirchen 8 34
Solln -10 18; . -2.25 25.75; Deisenhofen 8 25.75
Kreuzstraße 14 38; . 10 34; Holzkirchen 8 34
Olympia-Einkaufszentrum -10.5 -10; Georg-Brauchle-Ring -10.5 -8.5; Westfriedhof -10.5 -7; Gern -10.5 -5; . -10.5 -3.7; Rotkreuzplatz -9 -2.2; Maillingerstraße -7.6 -2.2; Stiglmaierplatz -6.2 -2.2; . -5.4 -1.4; . -4.5 -0.5; Hauptbahnhof (U, Tram) -4 0
Hauptbahnhof (U, Tram) -4 0; Sendlinger Tor -2 2; Fraunhoferstraße 0 4; Kolumbusplatz 2 6; Candidplatz; Wettersteinplatz; St.-Quirin-Platz; Mangfallplatz 2 14
Kolumbusplatz 2 6; Silberhornstraße 4 8; Untersbergstraße 6 8; Giesing 8 8; Karl-Preis-Platz 10 8; Innsbrucker Ring 12 6; Josephsburg 14 4; . 15 3; Kreillerstraße 16 3; Trudering 18 3; Moosfeld 19.7 1.3; Messestadt West 21.4 -0.4; Messestadt Ost 23.1 -2.1
Hauptbahnhof (U, Tram) -4 0; Königsplatz; Theresienstraße; Josephsplatz; Hohenzollernplatz; Scheidplatz -4 -10; Milbertshofen; Frankfurter Ring; Am Hart -4 -15; . -4 -16; Harthof -6 -18; Dülferstraße; Hasenbergl; Feldmoching -14 -18
Scheidplatz -4 -10; Petuelring; Olympiazentrum; Oberwiesenfeld; Olympia-Einkaufszentrum -10.5 -10; Moosacher St.-Martins-Platz; Moosach -14 -10
Scheidplatz -4 -10; Bonner Platz -2 -10; . -1 -9; Münchner Freiheit 0 -8; Giselastraße; Universität; Odeonsplatz 0 -2; Marienplatz 0 0; Sendlinger Tor -2 2; Goetheplatz; Poccistraße; Implerstraße -7 7
Implerstraße -7 7; Brudermühlstraße -7 9; Thalkirchen (Tierpark) -7 11; Obersendling -8.5 12.5; . -12 16; Aidenbachstraße -13 16; Machtlfinger Straße; Forstenrieder Allee; Basler Straße; Fürstenried West -21 16
Implerstraße -7 7; . -9 9; Harras -10 9; Partnachplatz; Westpark; Holzapfelkreuth; Haderner Stern; Großhadern; Klinikum Großhadern -22 9
Münchner Freiheit 0 -8; Dietlindenstraße; . 0 -11; . 2 -13; Nordfriedhof 2 -14; Alte Heide; Studentenstadt; Freimann; Kieferngarten; Fröttmaning; Garching-Hochbrück; Garching; Garching, Forschungszentrum 2 -28
Laimer Platz -14 4; Friedenheimer Straße; Westendstraße -11.3 4; Heimeranplatz -10 4; Schwanthalerhöhe -8 4; Theresienwiese -6 2; . -5.3 1.3; . -4.7 0.7; Hauptbahnhof (U, Tram) -4 0; Karlsplatz (Stachus) -2 0; . -1 -1; Odeonsplatz 0 -2; Lehel 2 -2; Max-Weber-Platz 4 -2; Prinzregentenplatz 5.5 -3.5; . 6 -4; Böhmerwaldplatz 6 -5; Richard-Strauss-Straße; Arabellapark 6 -8.5
Max-Weber-Platz 4 -2; . 4.5 -1.5; . 5 -1; Ostbahnhof 6 0; . 7 1; . 8 2; Innsbrucker Ring 12 6; Michaelibad 14 8; Quiddestraße; Neuperlach Zentrum; Therese-Giehse-Allee; Neuperlach Süd 14 16
"""

# Tram: gleiche Regeln. Wo sie neben einer U- oder S-Bahn liegt, haben beide dieselben Knicke, dann rücken die Linien
# in der Karte nebeneinander
TRAM = """
Hauptbahnhof (U, Tram) -4 0; Hauptbahnhof Nord -4.5 -0.5; Karlstraße -5.4 -1.4; Stiglmaierplatz -6.2 -2.2; Sandstraße; Hochschule München (Lothstr.); Leonrodplatz -8.5 -4.5; Heideckstraße; Olympiapark West; Borstei -10.3 -6.3; . -10.5 -6.5; Westfriedhof -10.5 -7; . -11.6 -7; Hanauer Straße -12.2 -7.6; Wintrichring; Hugo-Troendle-Straße; Pelkovenstraße; . -14 -9.4; Moosach -14 -10
Borstei -10.3 -6.3; Stadtwerke München -10 -6.7; . -10.3 -7; Westfriedhof -10.5 -7
Karlsplatz (Stachus) -2 0; . -2.5 -0.5; Hauptbahnhof Nord -4.5 -0.5; . -4.7 -0.5; Hopfenstraße -5.2 -0.5; . -5.5 -0.5; Hackerbrücke -6 0; . -7.3 -1.3; Deroystraße; Marsstraße; Donnersbergerstraße; Burghausener Straße; Briefzentrum; Steubenplatz; . -10.1 -1.3; Kriemhildenstraße -10.5 -1.7; Romanplatz -11 -2.2; Schloss Nymphenburg; Dall'Armistraße; . -13 -4.2; Maria-Ward-Straße -13 -4.7; . -13 -5.2; Botanischer Garten -14 -5.2; Amalienburgstraße -15 -5.2
Karlsplatz (Stachus) -2 0; . -2.7 0.7; . -3.3 0.7; Hauptbahnhof (U, Tram) -4 0
Karlsplatz (Stachus) -2 0; . -2.7 0.7; Hauptbahnhof Süd -4.7 0.7
Hauptbahnhof (U, Tram) -4 0; Hauptbahnhof Süd -4.7 0.7; . -5.3 1.3; Holzkirchner Bahnhof -6 1.3; Hermann-Lingg-Straße; Holzapfelstraße; Schrenkstraße; Trappentreustraße; Barthstraße; Am Lokschuppen; Lautensackstraße -10.4 1.3; Agnes-Bernauer-Straße; Fürstenrieder Straße -11.8 1.3; Agnes-Bernauer-Platz; Willibaldplatz; Lohensteinstraße; Westbad; Am Knie -14.2 1.3; . -14.7 1.3; Offenbachstraße -15 1; Rathaus Pasing -15.5 0.5; Pasing -16 0
Lautensackstraße -10.4 1.3; . -11.3 2.2; Siglstraße; Hans-Thonauer-Straße; Westendstraße -11.3 4; . -11.3 5; Fachnerstraße; . -12.3 6; Säulingstraße; Stegener Weg; Ammerseestraße -14 6; Senftenauerstraße -15 6; Gondrellplatz -16 6
Fürstenrieder Straße -11.8 1.3; . -14 3.5; Laimer Platz -14 4; Aindorferstraße; Ammerseestraße -14 6
Karlsplatz (Stachus) -2 0; Sendlinger Tor -2 2; Müllerstraße -1 2; Reichenbachplatz 0 2; Isartor 2 0
Müllerstraße -1 2; . -0.5 2; . 0 2.5; Fraunhoferstraße 0 4; . 0.5 4.5; Eduard-Schmid-Straße 1.4 4.5; Mariahilfplatz; Ostfriedhof 4 4.5; . 4.5 4.5; St.-Martins-Platz; Werinherstraße; Giesing 8 8; . 7 9; Chiemgaustraße; Schwanseestraße 7 11
Karlsplatz (Stachus) -2 0; Ottostraße; Karolinenplatz; Pinakotheken; Schellingstraße; Nordendstraße; Elisabethplatz; Kurfürstenplatz -2 -7; Clemensstraße -2 -8; Karl-Theodor-Straße -3 -9; Scheidplatz -4 -10
Kurfürstenplatz -2 -7; . -3 -8; Hohenzollernplatz -4 -8; Nordbad -5 -8; Barbarastraße; Infanteriestraße; Leonrodplatz -8.5 -4.5; . -9 -4; Fasaneriestraße; Albrechtstraße; Rotkreuzplatz -9 -2.2; Volkartstraße; Neuhausen; Renatastraße; Hubertusstraße; Romanplatz -11 -2.2
Nordbad -5 -8; . -5.625 -8.625; Herzogstraße; Ackermannstraße; Gartenstraße; Petuelring -5.625 -10
Münchner Freiheit 0 -8; . -1 -9; Potsdamer Straße -1 -10.2; Parzivalplatz -1 -11.5; Schwabinger Tor; Am Münchner Tor; Anni-Albers-Straße; Domagkstraße; Schwabing Nord -1 -16.5
Scheidplatz -4 -10; . -2.5 -11.5; Kölner Platz -2 -11.5; Parzivalplatz -1 -11.5
Karlsplatz (Stachus) -2 0; Lenbachplatz -1 -1; Marienplatz (Theatinerstraße) 0 -1; Nationaltheater; Kammerspiele; Maxmonument 2 -1; Maximilianeum 3 -1; Max-Weber-Platz 4 -2; Flurstraße; Grillparzerstraße; Einsteinstraße; Vogelweideplatz; Riedenburger Straße; . 9 -2; Berg am Laim 11 0
Lehel 2 -2; Maxmonument 2 -1; Mariannenplatz; Isartor 2 0
Lehel 2 -2; Nationalmuseum/Haus der Kunst; Paradiesstraße; . 2 -5; Tivolistraße; Mauerkircherstraße; Herkomerplatz 4 -7; Effnerplatz 5 -8; Arabellastraße; Arabellapark/Klinikum Bogenh. 7 -10; Cosimabad 7 -11; Schlösselgarten; Prinz-Eugen-Park; Taimerhofstraße; Regina-Ullmann-Straße; Fritz-Meyer-Weg; St. Emmeram 7 -17
Herkomerplatz 4 -7; Bundesfinanzhof; Sternwartstraße; Holbeinstraße; Friedensengel/Villa Stuck; Max-Weber-Platz 4 -2; Wiener Platz 4 -1.4; . 4 -1; Am Gasteig 3.6 -0.6; . 3.4 -0.4; Deutsches Museum 2.9 -0.4; . 2.4 -0.4; Isartor 2 0
Max-Weber-Platz 4 -2; Max-Weber-Platz (Johannispl.) 4.5 -1.5; Wörthstraße 5 -1; Ostbahnhof 6 0; . 7 1; Haidenauplatz; Ampfingstraße; Schlüsselbergstraße; Baumkirchner Straße; Mutschellestraße; . 14 1; Kreillerstraße 16 3; St.-Veit-Straße 17 4
Max-Weber-Platz 4 -2; . 4.5 -1.5; Wörthstraße 5 -1
Wörthstraße 5 -1; Rosenheimer Platz 4 0; Regerplatz; Carl-Amery-Platz; Ostfriedhof 4 4.5; Silberhornstraße 4 8; Tegernseer Landstraße; Wettersteinplatz 2 10; Kurzstraße; Südtiroler Straße; Tiroler Platz; Authariplatz; Theodolindenplatz; Klinikum Harlaching; Menterschwaige; Großhesseloher Brücke; Schilcherweg; Grünwald, Bavariafilmplatz; Grünwald, Robert-Koch-Straße; Grünwald, Parkplatz; Grünwald, Ludwig-Thoma-Straße; Grünwald, Derbolfinger Pl. -7.5 19.5
"""


def layout():
    """Stationen {Name: (x, y)} und Knicke {(Tram?, Name, Name): [(x, y), …]}"""
    pos, bends = {}, {}
    for tram, chain in [(False, c) for c in CHAINS.strip().splitlines()] + [(True, c) for c in TRAM.strip().splitlines()]:
        items = []
        for part in chain.split(";"):
            w = part.split()
            try:
                x, y = float(w[-2]), float(w[-1])
                items.append((" ".join(w[:-2]), (x, y)))
            except (ValueError, IndexError):
                items.append((" ".join(w), pos.get(" ".join(w))))      # schon in einer früheren Kette verteilt
        # Stücke zwischen zwei festen Halten: freie Halte entlang des Wegs verteilen
        i = 0
        while i < len(items) - 1:
            j = i + 1
            while items[j][1] is None or items[j][0] == ".":
                j += 1
            seg, fixed = items[i:j + 1], [p for _, p in items[i:j + 1] if p]
            at = [0]
            for a, b in zip(fixed, fixed[1:]):
                at.append(at[-1] + math.dist(a, b))
            free = [n for n, p in seg if p is None]
            stops = [(items[i][0], 0)] + [(n, at[-1] * (k + 1) / (len(free) + 1)) for k, n in enumerate(free)] + [(items[j][0], at[-1])]
            for n, d in stops:
                k = max(m for m in range(len(at) - 1) if at[m] <= d)
                f = (d - at[k]) / (at[k + 1] - at[k])
                p = tuple(round(fixed[k][c] + (fixed[k + 1][c] - fixed[k][c]) * f, 3) for c in (0, 1))
                assert pos.setdefault(n, p) == p, f"{n} liegt an zwei Stellen: {pos[n]} und {p}"
            for (a, da), (b, db) in zip(stops, stops[1:]):
                mid = [fixed[k] for k in range(1, len(fixed) - 1) if da + 1e-6 < at[k] < db - 1e-6]
                if mid:
                    bends[tram, a, b] = mid
            i = j
    return pos, bends


def place_rest(geo, pos):
    """geo: {Name: (x, y) in Metern}. Halte ohne festen Platz wandern mit ihren Nachbarn: Grundabbildung aus der
    Verkleinerung der ganzen Karte, dazu der gewichtete Versatz der festen Halte in der Nähe."""
    known = [(geo[n], p) for n, p in pos.items() if n in geo]
    scale = sum(math.hypot(*p) * math.hypot(*g) for g, p in known) / sum(math.hypot(*g) ** 2 for g, _ in known)
    out = {}
    for n, g in geo.items():
        if n in pos:
            out[n] = pos[n]
            continue
        near = sorted((math.dist(g, k), k, p) for k, p in known)[:8]
        w = [1 / (d + 60) ** 2 for d, _, _ in near]
        far = near[0][0]
        zoom = scale * (2.2 if far < 6000 else 1)          # Innenstadt ist im Plan größer als das Umland
        x, y = (sum(a * (p[c] + (g[c] - k[c]) * zoom) for a, (_, k, p) in zip(w, near)) / sum(w) for c in (0, 1))
        out[n] = (round(x, 2), round(y, 2))
    return out
