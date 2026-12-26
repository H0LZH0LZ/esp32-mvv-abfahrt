"""Streckenplan der Fahrplankarte: eigenes, vereinfachtes Netz in 45-Grad-Winkeln, nicht vom Plan des MVV übernommen.

Je Kette Stationen in Fahrtrichtung. Mit Koordinaten steht eine Station fest, ohne wird sie gleichmäßig auf dem Weg
zwischen den festen verteilt; "." ist ein Knick ohne Halt. x nach rechts, y nach unten, Marienplatz ist (0, 0),
der Abstand auf der Stammstrecke ist 2. Halte ohne Platz (Tram, fernere Bahnhöfe) schiebt place_rest() dazu.
"""
import math

CHAINS = """
Pasing -16 0; Laim -12 0; Hirschgarten; Donnersbergerbrücke -8 0; Hackerbrücke; München Hbf -4 0; Karlsplatz (Stachus) -2 0; Marienplatz 0 0; Isartor 2 0; Rosenheimer Platz 4 0; Ostbahnhof 6 0; Leuchtenbergring 8.5 0; Berg am Laim 11 0
Laim -12 0; . -15.5 -3.5; . -15.5 -8.5; Moosach -14 -10; Fasanerie; Feldmoching -14 -18; Oberschleißheim -14 -22; Unterschleißheim; Lohhof; Eching; . -6 -30; Neufahrn -4 -30; Flughafen, Besucherpark 13 -30; Flughafen München 17 -30
Neufahrn -4 -30; Pulling -2 -32; Freising 0 -34; Marzling; Langenbach; Moosburg 6 -40
Laim -12 0; . -15.5 -3.5; Obermenzing -16 -4; . -18 -6; Untermenzing -18 -7; Allach -18 -10; Karlsfeld -18 -14; Dachau Bahnhof -18 -18; Hebertshausen; Röhrmoos; Vierkirchen-Esterhofen; Petershausen -18 -32
Dachau Bahnhof -18 -18; Dachau Stadt; Bachern; Schwabhausen; Niederroth; Markt Indersdorf; Arnbach; Erdweg; Kleinberghofen; Altomünster -36 -36
Pasing -16 0; . -17 -1; Langwied -19 -3; Lochhausen; Gröbenzell; Olching; Esting; Gernlinden; Maisach; Malching; Mammendorf -35 -19
Pasing -16 0; Leienfelsstraße; Aubing; Puchheim; Eichenau; Fürstenfeldbruck; Buchenau -36 0; . -40 0; . -43 3; Schöngeising; Grafrath; Türkenfeld; Geltendorf -43 20
Pasing -16 0; Westkreuz -18 2; Neuaubing -21 2; Freiham; Harthaus; Germering, Germering-Unterpfaffenhofen; Geisenbrunn -33 2; . -34 3; Gilching-Argelsried -36 5; . -38 7; Neugilching -38 8; Weßling; Steinebach; Seefeld-Hechendorf; Herrsching -38 20
Westkreuz -18 2; . -25 9; Lochham -25 10; Gräfelfing; Planegg; Stockdorf; Gauting; Starnberg Nord; Starnberg; Possenhofen; Feldafing; Tutzing -25 37
Pasing -16 0; . -14 2; . -11 2; Heimeranplatz -9 4
Donnersbergerbrücke -8 0; . -9 1; Heimeranplatz -9 4; Harras -9 9; Mittersendling -9 11; Siemenswerke -9 14.3; Solln -9 18; Großhesselohe, Isartalbahnhof; Pullach; Höllriegelskreuth; Buchenhain; Baierbrunn; Hohenschäftlarn; Ebenhausen-Schäftlarn; Icking; Wolfratshausen -9 40
Leuchtenbergring 8.5 0; . 11 -2.5; Daglfing 11 -5; Englschalking; Johanneskirchen; Unterföhring; Ismaning 11 -17; Hallbergmoos 11 -24; . 11 -28; Flughafen, Besucherpark 13 -30
Berg am Laim 11 0; . 15 -4; Riem 17 -4; Feldkirchen; Heimstetten; Grub; Poing; . 30 -4; Markt Schwaben 32 -6; Ottenhofen; St. Koloman; Aufhausen; Altenerding; Erding 32 -21
Berg am Laim 11 0; . 15 0; Trudering 18 3; Gronsdorf; Haar; Vaterstetten; Baldham; Zorneding; Eglharting; Kirchseeon; Grafing-Bahnhof 36 21; Grafing Stadt 39 21; Ebersberg 42 21
Ostbahnhof 6 0; . 7 1; . 8 2; St.-Martin-Straße 8 4; Giesing 8 6; . 8 10; Perlach 11 13; . 13 15; Neuperlach Süd 14 16; Neubiberg; Ottobrunn; Hohenbrunn; Wächterhof; Höhenkirchen-Siegertsbrunn; Dürrnhaar; Aying; Peiß; Großhelfendorf; Kreuzstraße 14 38
Giesing 8 6; . 8 10; Fasangarten 8 12; Fasanenpark; Unterhaching; Taufkirchen; Furth; Deisenhofen; Sauerlach; Otterfing; Holzkirchen 8 34
Solln -9 18; . -1.25 25.75; Deisenhofen 8 25.75
Kreuzstraße 14 38; . 10 34; Holzkirchen 8 34
Olympia-Einkaufszentrum -10.5 -10; Georg-Brauchle-Ring -10.5 -8.5; Westfriedhof -10.5 -7; Gern -10.5 -5.6; Rotkreuzplatz -10.5 -4.2; . -10.5 -3.2; . -9.5 -2.2; Maillingerstraße -7.8 -2.2; Stiglmaierplatz -5.7 -2.2; . -5 -2.2; . -4 -1.2; Hauptbahnhof (U, Tram) -4 0
Hauptbahnhof (U, Tram) -4 0; Sendlinger Tor -2 2; . -1 3; Fraunhoferstraße 0 4; . 1 5; Kolumbusplatz 2 6; Candidplatz; Wettersteinplatz 2 7.5; St.-Quirin-Platz; Mangfallplatz 2 11.5
Kolumbusplatz 2 6; Silberhornstraße 3.5 6; Untersbergstraße 5.7 6; Giesing 8 6; Karl-Preis-Platz 10 6; Innsbrucker Ring 12 6; Josephsburg 14 4; . 15 3; Kreillerstraße 16 3; Trudering 18 3; Moosfeld 19.7 1.3; Messestadt West 21.4 -0.4; Messestadt Ost 23.1 -2.1
Hauptbahnhof (U, Tram) -4 0; Königsplatz; Theresienstraße; Josephsplatz; Hohenzollernplatz; Scheidplatz -4 -10; Milbertshofen; Frankfurter Ring; Am Hart -4 -15; . -4 -16; Harthof -6 -18; Dülferstraße; Hasenbergl; Feldmoching -14 -18
Scheidplatz -4 -10; Petuelring; Olympiazentrum; Oberwiesenfeld; Olympia-Einkaufszentrum -10.5 -10; Moosacher St.-Martins-Platz; Moosach -14 -10
Scheidplatz -4 -10; . -2 -10; Bonner Platz -1 -9; Münchner Freiheit 0 -8; Giselastraße; Universität; Odeonsplatz 0 -2; Marienplatz 0 0; Sendlinger Tor -2 2; Goetheplatz; Poccistraße; Implerstraße -7 7
Implerstraße -7 7; Brudermühlstraße -7 9; Thalkirchen (Tierpark) -7 11; Obersendling -8 12; . -12 16; Aidenbachstraße -13 16; Machtlfinger Straße; Forstenrieder Allee; Basler Straße; Fürstenried West -21 16
Implerstraße -7 7; Harras -9 9; Partnachplatz; Westpark; Holzapfelkreuth; Haderner Stern; Großhadern; Klinikum Großhadern -22 9
Münchner Freiheit 0 -8; Dietlindenstraße 1 -9; . 2 -10; Nordfriedhof 2 -12; Alte Heide; Studentenstadt; Freimann; Kieferngarten; Fröttmaning; Garching-Hochbrück; Garching; Garching, Forschungszentrum 2 -28
Laimer Platz -12.4 4; Friedenheimer Straße; Westendstraße -10.6 4; Heimeranplatz -9 4; . -8 4; Schwanthalerhöhe -7.5 3.5; Theresienwiese -6 2; Hauptbahnhof (U, Tram) -4 0; Karlsplatz (Stachus) -2 0; Odeonsplatz 0 -2; Lehel 2 -2; Max-Weber-Platz 3.2 -2; . 4 -2; Prinzregentenplatz 5.2 -3.2; . 6 -4; Böhmerwaldplatz 6 -4.4; Richard-Strauss-Straße; Arabellapark 6 -5.8
Max-Weber-Platz 3.2 -2; . 4 -2; Ostbahnhof 6 0; . 7 1; . 8 2; Innsbrucker Ring 12 6; Michaelibad 14 8; Quiddestraße; Neuperlach Zentrum; Therese-Giehse-Allee; Neuperlach Süd 14 16
"""

# Tram: gleiche Regeln, vorn die Linien, für die die Kette gilt. Ein Tramhalt darf neben dem gleichnamigen Bahnhof liegen
# und je Linie woanders (Karlsplatz oben und unten). Liegen zwei Linien auf demselben Weg, brauchen sie dieselben Knicke
TRAM = """
20 29: Hauptbahnhof (U, Tram) -4.7 0; Hauptbahnhof Nord -4.7 -1.2
20 21 29: Hauptbahnhof Nord -4.7 -1.2; Karlstraße -5.2 -1.7; Stiglmaierplatz -5.7 -2.2; Sandstraße; Hochschule München (Lothstr.) -7.4 -3.9; Leonrodplatz -8.45 -4.95; Heideckstraße; Olympiapark West; Borstei -10 -6.5; Westfriedhof -10.5 -7
29: Sandstraße -6.55 -3.05; Hochschule München -7.4 -3.9
21: Borstei -10 -6.5; Stadtwerke München -10 -7.1; . -10 -7.2; . -10.2 -7.4; . -10.3 -7.4; . -10.5 -7.2; Westfriedhof -10.5 -7
20 29: Westfriedhof -10.5 -7; . -10.9 -7.4; Hanauer Straße -10.9 -7.8; . -10.9 -8.2; Wintrichring -11.5 -8.8; . -11.9 -9.2; Hugo-Troendle-Straße -12.6 -9.2; Pelkovenstraße -13.3 -9.2; . -13.6 -9.2; . -14 -9.6; Moosach -14 -10
16 17 20: Karlsplatz (Stachus) -2.9 1.2; . -4.3 1.2; . -4.7 0.8; Hauptbahnhof (U, Tram) -4.7 0
16 17: Hauptbahnhof (U, Tram) -4.7 0; Hauptbahnhof Nord -4.7 -1.2; Hopfenstraße -5.6 -1.2; Hackerbrücke -6.4 -1.2; Deroystraße; Marsstraße; Donnersbergerstraße -8.4 -1.2; . -8.6 -1.2; Burghausener Straße -9.2 -1.8; Briefzentrum; Steubenplatz; Kriemhildenstraße -12.2 -4.8; . -13 -5.6; Romanplatz -13 -6
17: Romanplatz -13 -6; Schloss Nymphenburg -13 -6.7; Dall'Armistraße -13 -7.4; . -13 -7.9; . -13.4 -8.3; Maria-Ward-Straße -13.6 -8.3; Botanischer Garten; Amalienburgstraße -14.8 -8.3
18: Karlsplatz (Stachus) -2.9 1.2; . -4.3 1.2; . -5.1 1.2; Hauptbahnhof Süd -5.4 1.2
19 29: Hauptbahnhof (U, Tram) -4.7 0; . -4.7 0.8; . -5.1 1.2; Hauptbahnhof Süd -5.4 1.2
18 19 29: Hauptbahnhof Süd -5.4 1.2; Holzkirchner Bahnhof; Hermann-Lingg-Straße; Holzapfelstraße; Schrenkstraße; Trappentreustraße; Barthstraße; Am Lokschuppen; Lautensackstraße -10.6 1.2
19 29: Lautensackstraße -10.6 1.2; Agnes-Bernauer-Straße; Fürstenrieder Straße -12.4 1.2
14 19 29: Fürstenrieder Straße -12.4 1.2; Agnes-Bernauer-Platz; Willibaldplatz; Lohensteinstraße; Westbad; Am Knie; Offenbachstraße -15.6 1.2; . -15.8 1.2; . -16 1; Rathaus Pasing -16 0.7; Pasing -16 0
18: Lautensackstraße -10.6 1.2; Siglstraße; Hans-Thonauer-Straße; Westendstraße -10.6 4; Fachnerstraße; Säulingstraße -10.6 5.6; . -10.6 6; . -11 6.4; Stegener Weg -11.6 6.4; Ammerseestraße -12.9 6.4
14: Fürstenrieder Straße -12.4 1.2; Laimer Platz -12.4 4; Aindorferstraße -12.4 5.1; . -12.4 5.9; Ammerseestraße -12.9 6.4
14 18: Ammerseestraße -12.9 6.4; Senftenauerstraße; Gondrellplatz -14.9 6.4
16 17 18: Karlsplatz (Stachus) -2.9 1.2; . -2.4 1.2; . -2 1.6; Sendlinger Tor -2 2; Müllerstraße -1 3
27 28: Karlsplatz (Stachus) -2 0; . -2 1.6; Sendlinger Tor -2 2
16 17: Müllerstraße -1 3; . 0 3; Reichenbachplatz 1.1 1.9; . 2 1; Isartor 2 0.9
18: Müllerstraße -1 3; Fraunhoferstraße 0 4; . 1 5; Eduard-Schmid-Straße 1.8 5; Mariahilfplatz 3.1 5; Ostfriedhof 4.5 5; St.-Martins-Platz 5.8 5; . 6.5 5; Werinherstraße 7 5.5; . 7.4 5.9; Giesing 7.4 6.4; Chiemgaustraße 7.4 7.5; Schwanseestraße 7.4 8.6
27 28: Karlsplatz (Stachus) -2 0; Ottostraße -2 -1.7; Karolinenplatz; Pinakotheken; Schellingstraße; Nordendstraße; Elisabethplatz; Kurfürstenplatz -2 -7.6
12 28: Kurfürstenplatz -2 -7.6; . -2 -8; Clemensstraße -2 -8.5; Karl-Theodor-Straße -2 -9.3; Scheidplatz -2 -10
12 27: Kurfürstenplatz -2 -7.6; . -2.4 -8; Hohenzollernplatz -4 -8; Nordbad -5 -8
12: Nordbad -5 -8; . -5.4 -8; Barbarastraße -6.4 -7; Infanteriestraße -7.4 -6; Leonrodplatz -8.45 -4.95; Fasaneriestraße -8.95 -4.45; . -9.2 -4.2; Albrechtstraße -9.7 -4.2; Rotkreuzplatz -10.5 -4.2; . -10.8 -4.2; . -11.1 -4.5; Volkartstraße -11.1 -5.1; . -11.1 -5.7; . -11.4 -6; Neuhausen -11.6 -6; Renatastraße; Hubertusstraße; Romanplatz -13 -6
27: Nordbad -5 -8; . -5.4 -8; . -5.625 -8.225; Herzogstraße -5.625 -8.6; Ackermannstraße; Gartenstraße; Petuelring -5.625 -10
12: Scheidplatz -2 -10; . -1.5 -10.5; Kölner Platz -1.1 -10.5; . -0.4 -10.5; . 0 -10.9; Parzivalplatz 0 -11.2
23: Münchner Freiheit 0 -8; Potsdamer Straße 0 -9.6; . 0 -10.9; Parzivalplatz 0 -11.2
12 23: Parzivalplatz 0 -11.2; Schwabinger Tor; Am Münchner Tor; Anni-Albers-Straße; Domagkstraße; Schwabing Nord 0 -16.2
21: Karlsplatz (Stachus) -2.9 -1; . -3.3 -1; . -4.3 -1; . -4.5 -1; Hauptbahnhof Nord -4.7 -1.2
20 29: Karlsplatz (Stachus) -2.9 1.2; . -2.9 -0.6; . -3.3 -1; . -4.3 -1; . -4.5 -1; Hauptbahnhof Nord -4.7 -1.2
19: Karlsplatz (Stachus) -2.9 -1; . -3.3 -1; . -4.3 -1; . -4.7 -0.6; Hauptbahnhof (U, Tram) -4.7 0
19 21: Karlsplatz (Stachus) -2.9 -1; Lenbachplatz -1.2 -1; Marienplatz (Theatinerstraße) -0.4 -1; Nationaltheater; Kammerspiele; Maxmonument 2 -1; Maximilianeum 2.6 -1; Max-Weber-Platz 3.2 -1
21: Max-Weber-Platz 3.2 -1; . 3.8 -1; . 4.2 -1; Flurstraße 5 -1; Grillparzerstraße; Einsteinstraße; Vogelweideplatz; Riedenburger Straße 9 -1; . 10.4 -1; . 11 -0.4; Berg am Laim 11 0
16: Isartor 2 0.9; Mariannenplatz 2 -0.55; Maxmonument 2 -1; Lehel 2 -2; Nationalmuseum/Haus der Kunst; Paradiesstraße; Tivolistraße 2 -5; . 2 -6; . 2.4 -6.4; Mauerkircherstraße 2.8 -6.4; Herkomerplatz 3.8 -6.4
16 17: Herkomerplatz 3.8 -6.4; Effnerplatz 4.6 -6.4; Arabellastraße; Arabellapark/Klinikum Bogenh. 6 -6.4; Cosimabad 6.9 -6.4; . 7.1 -6.4; . 7.5 -6.8; Schlösselgarten 7.5 -7.4; Prinz-Eugen-Park; Taimerhofstraße; Regina-Ullmann-Straße; Fritz-Meyer-Weg; St. Emmeram 7.5 -12
17: Herkomerplatz 3.8 -6.4; . 3.6 -6.4; . 3.2 -6; Bundesfinanzhof 3.2 -5.5; Sternwartstraße; Holbeinstraße; Friedensengel/Villa Stuck 3.2 -2.9; Max-Weber-Platz 3.2 -1; Wiener Platz 3.2 -0.55; Am Gasteig 3.2 0.5; . 3.2 0.6; . 2.9 0.9; Deutsches Museum 2.6 0.9; Isartor 2 0.9
19: Max-Weber-Platz 3.2 -1; . 3.8 -1; . 4.2 -1; . 4.7 -0.5; Wörthstraße 4.7 -0.4; . 4.7 0.5; . 5.1 0.9; Ostbahnhof 6 0.9; Haidenauplatz 7.2 0.9; . 7.6 0.9; . 8.6 1.9; Ampfingstraße 9 1.9; Schlüsselbergstraße; Baumkirchner Straße; Mutschellestraße 13.2 1.9; . 15.6 1.9; . 16 2.3; Kreillerstraße 16 3; St.-Veit-Straße 16 4.6
19 25: Max-Weber-Platz (Johannispl.) 3.8 -1; . 4.2 -1; . 4.7 -0.5; Wörthstraße 4.7 -0.4
25: Max-Weber-Platz 3.2 -1; . 3.8 -1; . 4.2 -1; . 4.7 -0.5; Wörthstraße 4.7 -0.4
19: Riedenburger Straße 9 -1; . 10.4 -1; . 11 -0.4; Berg am Laim 11 0
19: Grillparzerstraße 6 -1; . 7.2 0.2; Haidenauplatz 7.2 0.9
27: Fraunhoferstraße 0 4; . 1 5; Eduard-Schmid-Straße 1.8 5
25: Max-Weber-Platz 3.2 -1; Max-Weber-Platz (Johannispl.) 3.8 -1; . 4.2 -1; . 4.7 -0.5; Wörthstraße 4.7 -0.4; . 4.7 0.5; Rosenheimer Platz 4.7 0.9; Regerplatz; Carl-Amery-Platz 4.7 3.6; . 4.7 4.8; Ostfriedhof 4.5 5; Silberhornstraße 3.5 6; Tegernseer Landstraße; Wettersteinplatz 2 7.5; Kurzstraße; Südtiroler Straße; Tiroler Platz; Authariplatz; Theodolindenplatz; Klinikum Harlaching; Menterschwaige; Großhesseloher Brücke; Schilcherweg; Grünwald, Bavariafilmplatz; Grünwald, Robert-Koch-Straße; Grünwald, Parkplatz; Grünwald, Ludwig-Thoma-Straße; Grünwald, Derbolfinger Pl. -7.5 17
"""


# Reihenfolge der Linien im Bündel, abgemessen in den amtlichen Netzplänen 2027 des MVV (Schnellbahn und Tram).
# "Halt; Halt; …: Linien" von links nach rechts, in Richtung der genannten Halte gesehen. R = Regionalzug.
# Was hier nicht steht, ordnet die Karte selbst so, dass sich möglichst wenig kreuzt
BUNDLES = """
Pasing; Laim; Hirschgarten; Donnersbergerbrücke; Hackerbrücke; München Hbf; Karlsplatz (Stachus); Marienplatz; Isartor; Rosenheimer Platz; Ostbahnhof; Leuchtenbergring; Berg am Laim: S1 S2 S3 S4 S5 S6 S8 R S7
Laim; Obermenzing: S2 S1
Laim; Moosach: S2 S1
Pasing; Westkreuz: R S6 S8 S5
Westkreuz; Neuaubing; Freiham; Harthaus; Germering, Germering-Unterpfaffenhofen; Geisenbrunn; Gilching-Argelsried; Neugilching; Weßling: S8 S5
Ostbahnhof; St.-Martin-Straße; Giesing; Fasangarten: R S5 S3
Berg am Laim; Trudering; Gronsdorf; Haar; Vaterstetten; Baldham; Zorneding: S4 S6 R
Heimeranplatz; Harras; Mittersendling; Siemenswerke; Solln; Großhesselohe, Isartalbahnhof; Pullach; Höllriegelskreuth: S7 S20
Münchner Freiheit; Giselastraße; Universität; Odeonsplatz; Marienplatz; Sendlinger Tor; Goetheplatz; Poccistraße; Implerstraße: U6 U3
Westendstraße; Heimeranplatz; Schwanthalerhöhe; Theresienwiese; Hauptbahnhof (U, Tram); Karlsplatz (Stachus); Odeonsplatz; Lehel; Max-Weber-Platz: U4 U5
Hauptbahnhof (U, Tram); Sendlinger Tor; Fraunhoferstraße; Kolumbusplatz: U2 U1
Karlsplatz (Stachus); Ottostraße; Karolinenplatz; Pinakotheken; Schellingstraße; Nordendstraße; Elisabethplatz; Kurfürstenplatz: 27 28
Kurfürstenplatz; Clemensstraße; Karl-Theodor-Straße; Scheidplatz: 28 12
Nordbad; Hohenzollernplatz; Kurfürstenplatz: 12 27
Parzivalplatz; Schwabinger Tor; Am Münchner Tor; Anni-Albers-Straße; Domagkstraße; Schwabing Nord: 12 23
Borstei; Olympiapark West; Heideckstraße; Leonrodplatz; Hochschule München (Lothstr.); Sandstraße; Stiglmaierplatz; Karlstraße; Hauptbahnhof Nord: 21 20
Romanplatz; Kriemhildenstraße; Steubenplatz; Briefzentrum; Burghausener Straße; Donnersbergerstraße; Marsstraße; Deroystraße; Hackerbrücke; Hopfenstraße; Hauptbahnhof Nord: 16 17
Hauptbahnhof Nord; Hauptbahnhof (U, Tram): 20 19 16 17
Hauptbahnhof (U, Tram); Karlsplatz (Stachus): 20 16 17 18
Karlsplatz (Stachus); Sendlinger Tor: 16 17 18 28 27
Sendlinger Tor; Müllerstraße: 16 17 18
Müllerstraße; Reichenbachplatz; Isartor: 16 17
Herkomerplatz; Effnerplatz; Arabellastraße; Arabellapark/Klinikum Bogenh.; Cosimabad; Schlösselgarten; Prinz-Eugen-Park; Taimerhofstraße; Regina-Ullmann-Straße; Fritz-Meyer-Weg; St. Emmeram: 16 17
Lautensackstraße; Am Lokschuppen; Barthstraße; Trappentreustraße; Schrenkstraße; Holzapfelstraße; Hermann-Lingg-Straße; Holzkirchner Bahnhof; Hauptbahnhof Süd: 19 18
Pasing; Rathaus Pasing; Offenbachstraße; Am Knie; Westbad; Lohensteinstraße; Willibaldplatz; Agnes-Bernauer-Platz; Fürstenrieder Straße: 19 14
Gondrellplatz; Senftenauerstraße; Ammerseestraße: 14 18
Hauptbahnhof Nord; Karlsplatz (Stachus): 21 19 20
Karlsplatz (Stachus); Lenbachplatz; Marienplatz (Theatinerstraße); Nationaltheater; Kammerspiele; Maxmonument; Maximilianeum; Max-Weber-Platz: 21 19
Max-Weber-Platz; Max-Weber-Platz (Johannispl.); Wörthstraße: 19 25
"""


def spread(chain, pos, line=""):
    """Verteilt die Halte einer Kette. Liefert [(Name, Punkt)] und die Knicke {(Name, Name): [(x, y), …]}"""
    items, out, bends = [], [], {}
    for part in chain.split(";"):
        w = part.split()
        try:
            items.append((" ".join(w[:-2]), (float(w[-2]), float(w[-1]))))
        except (ValueError, IndexError):
            items.append((" ".join(w), pos.get(" ".join(w))))      # schon in einer früheren Kette verteilt
    i = 0
    while i < len(items) - 1:                                      # Stücke zwischen zwei festen Halten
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
            assert pos.setdefault(n, p) == p, f"{line} {n} liegt an zwei Stellen: {pos[n]} und {p}"
        for (a, da), (b, db) in zip(stops, stops[1:]):
            mid = [fixed[k] for k in range(1, len(fixed) - 1) if da + 1e-6 < at[k] < db - 1e-6]
            if mid:
                bends[a, b] = mid
        i = j
    return bends


def layout():
    """Stationen {Name: (x, y)}, Knicke {(Linie oder "", Name, Name): [(x, y), …]} und Tramhalte {(Linie, Name): (x, y)}"""
    pos, bends, tram = {}, {}, {}
    for chain in CHAINS.strip().splitlines():
        bends.update({("", a, b): m for (a, b), m in spread(chain, pos).items()})
    per_line = {}
    for row in TRAM.strip().splitlines():
        lines, chain = row.split(":", 1)
        for line in lines.split():
            bends.update({(line, a, b): m for (a, b), m in spread(chain, per_line.setdefault(line, {}), line).items()})
    for line, p in per_line.items():
        for n, xy in p.items():
            tram[line, n] = xy
            pos.setdefault(n, xy)
    return pos, bends, tram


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
