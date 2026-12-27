"""Streckenplan der Fahrplankarte: eigenes, vereinfachtes Netz in 45-Grad-Winkeln. Wo eine Linie
waagerecht, senkrecht oder schräg läuft, richtet sich nach dem Plan des MVV; Abstände und Maße sind eigene.

Je Kette Stationen in Fahrtrichtung. Mit Koordinaten steht eine Station fest, ohne wird sie gleichmäßig auf dem Weg
zwischen den festen verteilt; "." ist ein Knick ohne Halt. x nach rechts, y nach unten, Marienplatz ist (0, 0),
der Abstand auf der Stammstrecke ist 2. Halte ohne Platz (Tram, fernere Bahnhöfe) schiebt place_rest() dazu.
"""
import math

CHAINS = """
Pasing -16 0; Laim -12 0; Hirschgarten; Donnersbergerbrücke -8 0; Hackerbrücke; München Hbf -4.5 0; Karlsplatz (Stachus) -2 0; Marienplatz 0 0; Isartor 2 0; Rosenheimer Platz 4 0; Ostbahnhof 6 0; Leuchtenbergring 8.5 0; Berg am Laim 11 0
Laim -12 0; . -15.5 -3.5; . -15.5 -8.5; Moosach -14 -10; Fasanerie -12 -12; Feldmoching -10 -14; Oberschleißheim -6.25 -17.75; Unterschleißheim -2.5 -21.5; . -1 -23; Lohhof 0.5 -23; Eching 3 -23; Neufahrn 5.5 -23; . 6 -23; Flughafen, Besucherpark 13 -23; Flughafen München 17 -23
Neufahrn 5.5 -23; . 6 -23; Pulling 7.5 -24.5; . 10 -27; Freising 11.5 -27; Marzling; Langenbach; Moosburg 19 -27; Bruckberg; Gündlkofen; Landshut Hbf 28 -27
Laim -12 0; . -15.5 -3.5; Obermenzing -16 -4; . -18 -6; Untermenzing -18 -7; Allach -18 -10; Karlsfeld -18 -13; Dachau Bahnhof -18 -16; Hebertshausen; Röhrmoos; Vierkirchen-Esterhofen; Petershausen -18 -28
Dachau Bahnhof -18 -16; . -19 -17; Dachau Stadt -20.5 -17; Bachern -23 -17; . -25 -17; . -26 -18; Schwabhausen -26 -19; Niederroth; Markt Indersdorf; Arnbach; Erdweg; Kleinberghofen; Altomünster -26 -28
Pasing -16 0; . -17 -1; Langwied -19 -3; Lochhausen; Gröbenzell; Olching; Esting; Gernlinden; Maisach; Malching; Mammendorf -35 -19
Pasing -16 0; . -17.6 0; Leienfelsstraße -20.2 0; Aubing; Puchheim; Eichenau; Fürstenfeldbruck -37 0; . -41 0; . -43 2; Buchenau -43 4; Schöngeising; Grafrath; Türkenfeld; Geltendorf -43 20
Pasing -16 0; . -17.6 0; . -19.5 1.9; Westkreuz -19.5 2.8; . -19.5 4; . -20.5 5; Neuaubing -22 5; Freiham; Harthaus; Germering, Germering-Unterpfaffenhofen -33 5; . -35 5; . -36 6; Geisenbrunn -36 7.5; Gilching-Argelsried; Neugilching; Weßling; Steinebach; Seefeld-Hechendorf; Herrsching -36 21
Westkreuz -19.5 2.8; . -19.5 4; Lochham -19.5 8; Gräfelfing; Planegg; Stockdorf; Gauting; Starnberg Nord; Starnberg; Possenhofen; Feldafing; Tutzing -19.5 36
Pasing -16 0; . -15.05 0.95; . -10.25 0.95; . -9.6 1.6; Heimeranplatz -9.6 4
Donnersbergerbrücke -8 0; . -9.6 1.6; Heimeranplatz -9.6 4; Harras -9.6 9; Mittersendling -9.6 10.8; Siemenswerke -9.6 13.3; Solln -9.6 15.8; Großhesselohe, Isartalbahnhof; Pullach; Höllriegelskreuth; Buchenhain; Baierbrunn; Hohenschäftlarn; Ebenhausen-Schäftlarn; Icking; Wolfratshausen -9.6 37
Leuchtenbergring 8.5 0; . 11 -2.5; Daglfing 11 -5; Englschalking; Johanneskirchen; Unterföhring; Ismaning; Hallbergmoos 11 -19; . 11 -21; Flughafen, Besucherpark 13 -23
Berg am Laim 11 0; . 15 -4; Riem 17 -4; Feldkirchen; Heimstetten; Grub; Poing; . 30 -4; Markt Schwaben 32 -6; Ottenhofen; St. Koloman; Aufhausen; Altenerding; Erding 32 -18
Berg am Laim 11 0; . 15 0; Trudering 18 3; Gronsdorf 20.5 5.5; . 22 7; Haar 24 7; Vaterstetten 27 7; Baldham 30 7; Zorneding 33 7; . 35 7; . 36 8; Eglharting 36 10; Kirchseeon 36 14; Grafing-Bahnhof 36 18; . 36 20; . 37 21; Grafing Stadt 39 21; . 41 21; . 42 20; Ebersberg 42 17
Ostbahnhof 6 0; . 5.6 0; . 4.1 1.5; . 4.1 2.1; St.-Martin-Straße 6 4; Giesing 8 6; . 8 10; Perlach 11 13; . 13 15; Neuperlach Süd 14 16; Neubiberg; Ottobrunn; Hohenbrunn; Wächterhof; Höhenkirchen-Siegertsbrunn; Dürrnhaar; Aying; Peiß; Großhelfendorf; Kreuzstraße 14 38
Giesing 8 6; . 8 10; Fasangarten 8 12; Fasanenpark; Unterhaching; Taufkirchen; Furth; Deisenhofen; Sauerlach; Otterfing; Holzkirchen 8 34
Solln -9.6 15.8; . 0.35 25.75; Deisenhofen 8 25.75
Kreuzstraße 14 38; . 10 34; Holzkirchen 8 34
Olympia-Einkaufszentrum -10.5 -10; Georg-Brauchle-Ring -10.5 -8.5; Westfriedhof -10.5 -7; Gern -10.5 -5.6; Rotkreuzplatz -10.5 -4.2; . -10.5 -3.2; . -9.5 -2.2; Maillingerstraße -7.8 -2.2; Stiglmaierplatz -5.7 -2.2; . -5 -2.2; . -4 -1.2; Hauptbahnhof (U, Tram) -4 0.72
Hauptbahnhof (U, Tram) -4 0.72; . -4 1.25; Sendlinger Tor -2.4 2.85; Fraunhoferstraße -0.6 4.65; Kolumbusplatz 0.75 6; Candidplatz; Wettersteinplatz 0.75 8.75; St.-Quirin-Platz; Mangfallplatz 0.75 12
Kolumbusplatz 0.75 6; Silberhornstraße 3.5 6; Untersbergstraße 5.7 6; Giesing 8 6; Karl-Preis-Platz 10 6; Innsbrucker Ring 12 6; Josephsburg 14 4; . 15 3; Kreillerstraße 16 3; Trudering 18 3; Moosfeld 19.7 1.3; Messestadt West 21.4 -0.4; Messestadt Ost 23.1 -2.1
Hauptbahnhof (U, Tram) -4 0.72; . -4 -1.2; Königsplatz -4 -1.7; Theresienstraße; Josephsplatz; Hohenzollernplatz -4 -8; Scheidplatz -4 -10; Milbertshofen -4 -11.3; Frankfurter Ring -4 -12.6; . -4 -13.2; . -4.8 -14; Am Hart -5.2 -14; Harthof; Dülferstraße; Hasenbergl; Feldmoching -10 -14
Scheidplatz -4 -10; Petuelring; Olympiazentrum; Oberwiesenfeld; Olympia-Einkaufszentrum -10.5 -10; Moosacher St.-Martins-Platz; Moosach -14 -10
Scheidplatz -4 -10; . -2 -10; Bonner Platz -1 -9; Münchner Freiheit 0 -8; Giselastraße; Universität; Odeonsplatz 0 -2; Marienplatz 0 0
Implerstraße -7 8.25; Poccistraße -5.15 6.4; Goetheplatz -3.35 4.6
Implerstraße -7 8.25; Brudermühlstraße -7 9.5; Thalkirchen (Tierpark) -7 10.8; . -7 11.6; . -7.8 12.4; Obersendling -8.7 12.4; Aidenbachstraße -11.2 12.4; Machtlfinger Straße; Forstenrieder Allee; Basler Straße; Fürstenried West -17.5 12.4
Implerstraße -7 8.25; . -7.75 9; Harras -9.6 9; Partnachplatz; Westpark; Holzapfelkreuth; Haderner Stern; Großhadern; Klinikum Großhadern -18 9
Münchner Freiheit 0 -8; Dietlindenstraße 1 -9; . 2 -10; Nordfriedhof 2 -11; Alte Heide; Studentenstadt; Freimann; Kieferngarten; Fröttmaning; Garching-Hochbrück; Garching; Garching, Forschungszentrum 2 -21
Laimer Platz -12.4 4; Friedenheimer Straße; Westendstraße -10.6 4; Heimeranplatz -9.6 4; . -8.85 4; Schwanthalerhöhe -8.2 3.35; Theresienwiese -6.9 2.05
Odeonsplatz 0 -2; Lehel 2 -2; Max-Weber-Platz 3.2 -2; . 5.2 -2; . 6 -2.8; Prinzregentenplatz 6 -3.4; Böhmerwaldplatz; Richard-Strauss-Straße; Arabellapark 6 -5.8
Max-Weber-Platz 3.2 -2; . 5.2 -2; . 6 -1.2; Ostbahnhof 6 0; . 7 1; . 8 2; Innsbrucker Ring 12 6; Michaelibad 14 8; Quiddestraße; Neuperlach Zentrum; Therese-Giehse-Allee; Neuperlach Süd 14 16
"""

# Regionalzüge im Umland und darüber hinaus. Weit entfernte Halte liegen dichter
REGIO = """
Freising 11.5 -27; . 10 -27; . 7.5 -24.5; . 9 -23; Flughafen, Besucherpark 13 -23
Petershausen -18 -28; Paindorf; Reichertshausen (Ilm); Pfaffenhofen (Ilm); Rohrbach (Ilm); Baar-Ebenhausen; Ingolstadt Hbf -18 -35; Ingolstadt Nord -18 -36; Ingolstadt Audi; Gaimersheim; Eitensheim; Tauberfeld; Adelschlag; Eichstätt Bahnhof; Dollnstein; Solnhofen; Pappenheim; Treuchtlingen -18 -48; Weißenburg (Bay); Ellingen (Bay); Pleinfeld; Mühlstetten; Georgensgmünd; Unterheckenhofen; Roth; Schwabach; Nürnberg Hbf -18 -60
Ingolstadt Nord -18 -36; . -16 -38; Kinding (Altmühltal) -16 -44; Allersberg (Rothsee) -16 -52; . -16 -58; Nürnberg Hbf -18 -60
Landshut Hbf 28 -27; . 29 -27; . 31 -29; Ergoldsbach 31 -30; Neufahrn (Niederbay); Eggmühl; Hagelstadt; Köfering; Obertraubling; Regensburg-Burgweinting; Regensburg Hbf 31 -42; Regenstauf; Maxhütte-Haidhof; Schwandorf 31 -47; Schwarzenfeld (Oberpf); Nabburg; Weiden (Oberpf); Altenstadt (Waldnaab); Wiesau (Oberpf); Marktredwitz; Hof Hbf 31 -59
Regensburg Hbf 31 -42; . 29 -44; Regensburg-Prüfening 27 -44; Etterzhausen; Undorf; Beratzhausen; Parsberg; Neumarkt (Oberpf); . 0 -44; . -16 -60; Nürnberg Hbf -18 -60
Schwandorf 31 -47; . 33 -49; Roding 35 -49; Cham (Oberpf); Furth im Wald; Furth im Wald (Gr); Domazlice; Holysov; Plzen Jizni predmest; Plzen hl.n.; Praha-Smichov; Praha hl.n.; Praha-Holesovice 55 -49
Landshut Hbf 28 -27; . 29 -27; Wörth (Isar) 36 -27; Dingolfing; Landau (Isar); Wallersdorf; Plattling; Osterhofen (Niederbay); Vilshofen (Niederbay); Passau Hbf 70 -27
Landshut Hbf 28 -27; . 28 -26; . 30 -24; Landshut Süd 32 -24; Geisenhausen; Vilsbiburg; Aich (Niederbay); . 49 -24; . 52 -21; Egglkofen 52 -20; Neumarkt-St. Veit 52 -15; Rohrbach (Oberbay) 52 -10.5; Mühldorf 52 -6
Markt Schwaben 32 -6; Hörlkofen; Walpertskirchen; Thann-Matzbach; Dorfen; Schwindegg; Ampfing; Mühldorf 52 -6; Töging (Inn); Neuötting; Marktl; Julbach; Simbach (Inn) 64 -6
Neumarkt-St. Veit 52 -15; . 54 -17; Massing 56 -17; Eggenfelden; Eggenfelden Mitte; Hebertsfelden; Pfarrkirchen; Anzenkirchen; Bad Birnbach; Bayerbach; Karpfham; Pocking; Ruhstorf; Sulzbach (Inn); Engertsham; Bad Höhenstadt; Fürstenzell; . 69 -17; . 70 -18; Neukirchen (Inn) 70 -20; Neustift (b Passau); Passau Hbf 70 -27
Mühldorf 52 -6; . 50 -4; . 50 -3; Waldkraiburg 50 -2; Jettenbach; Gars (Inn) Bahnhof; Soyen; Wasserburg (Inn) Bahnhof 50 13; Ramerberg; Rott (Inn) Bahnhof; Schechen; Rosenheim-Hochschule; Rosenheim 50 30
Mühldorf 52 -6; . 56 -2; Tüßling 58 -2; Garching a.d.Alz; Kirchweidach; Tittmoning-Wiesmühl; Fridolfing; . 74 -2; . 78 2; Kirchanschöring 78 6; Laufen (Oberbay); Freilassing 78 30
Ebersberg 42 17; Steinhöring 42 14.5; Tulling 42 12; . 42 11; . 43 10; Forsting 44.5 10; Edling 46.5 10; . 47 10; Wasserburg (Inn) Bahnhof 50 13
Grafing-Bahnhof 36 18; . 36 20; . 37 21; Aßling 38.5 22.5; Ostermünchen; Großkarolinenfeld 43.5 27.5; . 46 30; Rosenheim 50 30; Raubling; Brannenburg; Flintsbach; Oberaudorf; Kiefersfelden; Kufstein 65 45
Kreuzstraße 14 38; . 16 40; Westerham 18 40; Feldolling; Bruckmühl; Heufeldmühle; Hinrichssegen; Heufeld; Bad Aibling; Bad Aibling Kurpark; Kolbermoor; . 40 40; Rosenheim-Aicherpark 46 34; Rosenheim 50 30
Rosenheim 50 30; Bad Endorf 54 30; Prien am Chiemsee 58 30; Bernau am Chiemsee; Übersee; Bergen (Oberbay); Traunstein; Teisendorf; Freilassing 78 30; Salzburg, Liefering; Salzburg, Taxham Europark; Salzburg, Aiglhof; Salzburg, Mülln-Altstadt; Salzburg Hbf 84 30
Prien am Chiemsee 58 30; . 59 31; . 59 32; Urschalling 59 33; Vachendorf; Umrathshausen Ort; Aschau im Chiemgau 59 38
Holzkirchen 8 34; Warngau; Schaftlach 8 41; Moosrain; Finsterwald; Gmund; Tegernsee 8 55
Schaftlach 8 41; . 5 44; Reichersbeuern 4 44; Bad Tölz 0 44; . -1 44; . -3 46; Gaißach -3 48; Obergries; Lenggries -3 55
Holzkirchen 8 34; . 10 36; Darching 13 39; Miesbach; Agatharied; Hausham; Schliersee 23 49; . 25 51; Fischhausen-Neuhaus 27 51; Fischbachau; Geitau; Osterhofen (Oberbay); Bayrischzell 39 51
Tutzing -19.5 36; . -15.5 40; Bernried -15 40; Seeshaupt -13 40; . -12.5 40; . -10.5 42; Iffeldorf -10.5 44; Penzberg; Bichl; Benediktbeuern; Kochel -10.5 56
Tutzing -19.5 36; Weilheim -19.5 42; Huglfing; Uffing am Staffelsee; Murnau -19.5 52; Ohlstadt; Eschenlohe; Oberau; Farchant; Garmisch-Partenkirchen -19.5 65; . -19.5 66; . -18.5 67; Klais -14.5 67; Mittenwald -8.5 67
Geltendorf -43 20; . -43 21; . -45 23; Kaufering -48 23; . -52 23; . -54 25; Buchloe -56 25; . -57 25; . -59 27; Kaufbeuren -59 30; Biessenhofen -59 33; Ebenhofen; Marktoberdorf Nord; Marktoberdorf; Marktoberdorf Schule; Leuterschach; Lengenwang; Seeg; Weizern-Hopferau; Füssen -59 56
Biessenhofen -59 33; . -61 35; Günzach -65 35; Kempten (Allgäu) Hbf -70 35; Martinszell (Allgäu); Immenstadt -76 35; Oberstaufen; Röthenbach (Allgäu); Heimenkirch; Hergatz -84 35; Lindau-Insel -88 35; Lindau-Reutin -90 35
Immenstadt -76 35; . -78 37; Blaichach (Allgäu) -78 38; Sonthofen; Altstädten (Allgäu); Fischen; Langenwang (Schwab); Oberstdorf -78 47
Buchloe -56 25; Türkheim -61 25; Rammingen (Bay); Mindelheim; Stetten (Schwab); Sontheim (Schwab); Memmingen -72 25; Tannheim (Württ); Marstetten-Aitrach; Aichstetten; Leutkirch; Kißlegg; Wangen (Allgäu) -81 25; . -82 25; . -84 27; Hergatz -84 35
Mammendorf -35 -19; Haspelmoor -37 -21; Althegnenberg -39 -23; . -41 -25; Mering -44 -25; Mering-St. Afra; Kissing; Augsburg-Hochzoll; Augsburg Haunstetterstraße; Augsburg Hbf -54 -25; Augsburg-Oberhausen -56 -25; Neusäß -59 -25; Westheim (Schwab); Diedorf (Schwab); Gessertshausen; Kutzenhausen; Dinkelscherben; Freihalden; Jettingen; Burgau (Schwab); Mindelaltheim; Offingen; Günzburg; Leipheim; Nersingen; Neu-Ulm; Ulm Hbf -84 -25
Augsburg-Oberhausen -56 -25; . -57 -26; Gersthofen -57 -27; Gablingen; Langweid (Lech); Herbertshofen; Meitingen; Westendorf; Nordendorf; Mertingen Bahnhof; Bäumenheim; Donauwörth -57 -39; . -57 -43; . -52 -48; Otting-Weilheim -40 -48; Treuchtlingen -18 -48
Donauwörth -57 -39; . -58 -40; Wörnitzstein -60 -40; Ebermergen; Harburg (Schwab); Hoppingen; Möttingen; Nördlingen; Pflaumloch; Trochtelfingen (b Bopfingen); Bopfingen; Aufhausen (Württ); Lauchheim; Westhausen; Goldshöfe; Hofen (b Aalen); Wasseralfingen; Aalen Hbf -84 -40
Treuchtlingen -18 -48; . -21 -51; Gunzenhausen -23 -51; Muhr am See; Triesdorf; Ansbach; Oberdachstetten; Burgbernheim-Wildbad; Steinach (bei Rothenburg ob der Tauber); Uffenheim; Marktbreit; Ochsenfurt; Goßmannsdorf; Winterhausen; Würzburg-Heidingsfeld Ost; Würzburg Süd; Würzburg Hbf -51 -51
"""

# Strecken aus den amtlichen Plänen, für die der offene Datensatz keine Fahrten enthält. Die Karte zeichnet sie
# gestrichelt und ohne Züge. "Linien: Kette"
# Die Verlängerung der U5 nach Pasing ist im Bau. "(U)" unterscheidet ihren Halt vom gleichnamigen Halt der Tram
OHNE_FAHRTEN = """
U5: Laimer Platz -12.4 4; Willibaldstraße (U) -13.4 4; . -14.1 4; Am Knie (U) -15 3.1; . -16 2.1; Pasing -16 0
RB67: Mering -44 -25; . -46 -23; Schmiechen -46 -12; Egling; Walleshausen; . -46 17; Geltendorf -43 20; . -43 21; . -41 23; St. Ottilien -41 24; Schondorf am Ammersee; Utting; Riederau; St. Alban; Dießen; Raisting -41 40; . -41 41; . -40 42; Weilheim -19.5 42
RB67: Weilheim -19.5 42; . -21.5 44; Peißenberg Nord -24 44; Peißenberg; Hohenpeißenberg; Peiting Ost; Peiting Nord; Schongau -47 44
RB69: Augsburg Hbf -54 -25; . -48 -19; Klosterlechfeld -48 2; Kaufering -48 23; Landsberg (Lech) Schule -48 26.5; Landsberg (Lech) -48 30
RB71 RB77: Augsburg Hbf -54 -25; . -56 -23; Schwabmünchen -56 1; Buchloe -56 25
RB73: Kempten (Allgäu) Hbf -70 35; . -72 37; Nesselwang -72 47; Pfronten-Weißbach; Pfronten-Ried; Pfronten-Steinach -72 56
RB60 RE62: Garmisch-Partenkirchen -19.5 65; . -19.5 66; . -20.5 67; Garmisch-Partenkirchen Hausberg -24 67; Untergrainau; Griesen (Oberbay) -38 67; Lermoos -46 67
RB63: Murnau -19.5 52; . -20.5 53; Murnau Ort -23 53; Seeleiten-Berggeist; Grafenaschau; Bad Kohlgrub; Bad Kohlgrub Kurhaus; Saulgrub; . -43 53; . -44 54; Altenau (Bay) -44 56; Unterammergau; Oberammergau -44 62
"""

# Tarifzonen, die im Plan "Zonen M bis 14" (Dezember 2026) stehen, in der offenen Haltestellenliste aber fehlen oder älter sind
ZONEN = """
Türkheim 9; Buchloe 8; Kaufbeuren 10; Biessenhofen 11; Ebenhofen 11; Marktoberdorf Nord 11; Marktoberdorf 11; Marktoberdorf Schule 11; Leuterschach 11; Lengenwang 12; Seeg 12; Weizern-Hopferau 13; Füssen 13; Günzach 12; Nesselwang 13; Pfronten-Weißbach 14; Pfronten-Ried 14; Pfronten-Steinach 14; Schwabmünchen 8
"""

# Farben der Regionalzüge, abgelesen im amtlichen Plan "Barrierefreiheit in den Zonen M bis 14" (Januar 2027). Linien in einer
# Zeile teilen sich dort einen Strich. Der Zug nach Hof heißt im Datensatz RE23, im Plan RE2
REGIO_FARBEN = """
RE1 D20A11; RE23 02B2B3; RE25 006767; RE3 5E3260; RE4 A24901; RE5 004170; RE9 004D76; RE22 EC6608; RE61 A24901; RE72 EF7D00; RE96 FBBA00
RE70 RE76 005346; RE80 RE89 008FBF; RB6 D20A11; RB16 F6AF95; RB33 C795AD; RB40 E8B26D; RB44 ABB240; RB45 79AED2; RB46 008791
RB48 C795AD; RB52 C795AD; RB54 007CBE; RB55 RB56 RB57 EF7D00; RB58 FBBA00; RB65 RB66 F6AF95; RB68 ABB240; RB74 D20A11; RB86 RB87 79AED2
"""

# Reihenfolge der Regionalzüge nebeneinander, abgemessen in den amtlichen Plänen. Wie BUNDLES: links nach rechts in Fahrtrichtung
REGIO_BUNDLES = """
Pasing; Laim; Hirschgarten; Donnersbergerbrücke; Hackerbrücke; München Hbf: RE23 RE25 RE3 RB33 RE1 RB16 RB86 RE9 RE80 RB74 RE72 RE70 RB68 RE96 RB65 RB6 RE61
Laim; Moosach; Fasanerie; Feldmoching; Oberschleißheim; Unterschleißheim; Lohhof; Eching; Neufahrn; Pulling; Freising; Marzling; Langenbach; Moosburg; Bruckberg; Gündlkofen; Landshut Hbf; Ergoldsbach; Neufahrn (Niederbay); Eggmühl: RB33 RE3 RE25 RE23 RE22
Laim; Obermenzing; Untermenzing; Allach; Karlsfeld; Dachau Bahnhof; Hebertshausen; Röhrmoos; Vierkirchen-Esterhofen; Petershausen; Paindorf: RB16 RE1
Althegnenberg; Haspelmoor; Mammendorf; Malching; Maisach; Gernlinden; Esting; Olching; Gröbenzell; Lochhausen; Langwied; Pasing: RB86 RE9 RE80
Buchloe; Kaufering; Geltendorf; Türkenfeld; Grafrath; Schöngeising; Buchenau; Fürstenfeldbruck; Eichenau; Puchheim; Aubing; Leienfelsstraße; Pasing: RB74 RE72 RE70 RB68 RE96 RB65 RB6 RE61
Buchloe; Kaufbeuren; Biessenhofen: RB68 RE70
Weilheim; Tutzing; Feldafing; Possenhofen; Starnberg; Starnberg Nord; Gauting; Stockdorf; Planegg; Gräfelfing; Lochham; Westkreuz; Pasing: RB74 RE72 RE70 RB68 RE96 RB65 RB6 RE61
Garmisch-Partenkirchen; Farchant; Oberau; Eschenlohe; Ohlstadt; Murnau; Uffing am Staffelsee; Huglfing; Weilheim: RB6 RE61
Garmisch-Partenkirchen; Klais; Mittenwald: RE61 RB6
München Hbf; Karlsplatz (Stachus); Marienplatz; Isartor; Rosenheimer Platz; Ostbahnhof; Leuchtenbergring; Berg am Laim: RB40 RE4 RE5 RB54
Berg am Laim; Trudering; Gronsdorf; Haar; Vaterstetten; Baldham; Zorneding; Eglharting; Kirchseeon; Grafing-Bahnhof: RE5 RB54
Grafing-Bahnhof; Aßling; Ostermünchen; Großkarolinenfeld; Rosenheim: RB48 RE5 RB54
Berg am Laim; Riem; Feldkirchen; Heimstetten; Grub; Poing; Markt Schwaben; Hörlkofen; Walpertskirchen; Thann-Matzbach; Dorfen; Schwindegg; Ampfing; Mühldorf: RB40 RE4
Heimeranplatz; Harras; Mittersendling; Siemenswerke; Solln; Deisenhofen; Sauerlach; Otterfing; Holzkirchen: RB58 RB55
Landshut Hbf; Landshut Süd; Geisenhausen; Vilsbiburg; Aich (Niederbay); Egglkofen; Neumarkt-St. Veit; Rohrbach (Oberbay); Mühldorf: RB46 RB45 RB44
"""

# Umstieg zu Fuß zwischen Halten mit verschiedenem Namen, im Plan gepunktet
UMSTIEG = [("Obersendling", "Siemenswerke")]

# Isar im Plan, selbst entworfen, auch in web/karte.html. Die Busse müssen auf ihrer Seite bleiben
ISAR = [(44, -25.5), (10, -25.5), (8.5, -24), (8.5, -21), (5.5, -18), (5.5, -9.9), (2.6, -7), (2.6, 3.4), (-7.95, 13.95), (-7.95, 41), (-5, 44), (-5, 57)]

# U-Bahn-Linien, die an einem Knoten einen eigenen Haltepunkt haben: gleiche Regeln wie bei der Tram, nur die betroffenen Stücke
EIGEN = """
U4 U5: Theresienwiese -6.9 2.05; . -5.9 1.05; Hauptbahnhof (U, Tram) -4.5 1.05; Karlsplatz (Stachus) -2 1.05; . -1.5 1.05; . -1.5 -1.4; . -0.9 -2; Odeonsplatz 0 -2
U3 U6: Marienplatz 0 0; . 0 1.25; Sendlinger Tor -1.6 2.85; Goetheplatz -3.35 4.6
"""

# Tram: gleiche Regeln, vorn die Linien, für die die Kette gilt. Ein Tramhalt darf neben dem gleichnamigen Bahnhof liegen
# und je Linie woanders (Karlsplatz oben und unten). Liegen zwei Linien auf demselben Weg, brauchen sie dieselben Knicke
TRAM = """
20 29: Hauptbahnhof (U, Tram) -5 0.72; . -5 -0.6; . -5 -0.9; Hauptbahnhof Nord -5 -1.5
20 21 29: Hauptbahnhof Nord -5 -1.5; Karlstraße -5.35 -1.85; Stiglmaierplatz -5.7 -2.2; Sandstraße; Hochschule München (Lothstr.) -7.4 -3.9; Leonrodplatz -8.45 -4.95; Heideckstraße; Olympiapark West; Borstei -10 -6.5; Westfriedhof -10.5 -7
21: Borstei -10 -6.5; Stadtwerke München -10 -7.1; . -10 -7.2; . -10.2 -7.4; . -10.3 -7.4; . -10.5 -7.2; Westfriedhof -10.5 -7
20 29: Westfriedhof -10.5 -7; Hanauer Straße; Wintrichring; Hugo-Troendle-Straße; Pelkovenstraße; Moosach -13.3 -9.8
20: Karlsplatz (Stachus) -3.1 1.6; . -4.6 1.6; . -5 1.2; Hauptbahnhof (U, Tram) -5 0.72
16 17: Karlsplatz (Stachus) -1.6 1.6; . -3.1 1.6; . -4.6 1.6; . -5 1.2; Hauptbahnhof (U, Tram) -5 0.72
16 17: Hauptbahnhof (U, Tram) -5 0.72; . -5 -0.6; . -5 -0.9; . -5.3 -1.2; Hauptbahnhof Nord -5.5 -1.2; Hopfenstraße -6.1 -1.2; Hackerbrücke -6.7 -1.2; Deroystraße; Marsstraße; Donnersbergerstraße -8.6 -1.2; . -9 -1.2; Burghausener Straße -9.6 -1.8; Briefzentrum; Steubenplatz; Kriemhildenstraße -12.6 -4.8; . -13.4 -5.6; Romanplatz -13.4 -6
17: Romanplatz -13.4 -6; Schloss Nymphenburg -13.4 -6.6; Dall'Armistraße -13.4 -7.2; . -13.4 -7.7; . -13.7 -8; Maria-Ward-Straße -13.9 -8; Botanischer Garten; Amalienburgstraße -14.9 -8
18: Karlsplatz (Stachus) -1.6 1.6; . -3.1 1.6; . -4.6 1.6; . -5.4 1.6; Hauptbahnhof Süd -5.6 1.6
19 29: Hauptbahnhof (U, Tram) -5 0.72; . -5 1.2; . -5 1.6; . -5.4 1.6; Hauptbahnhof Süd -5.6 1.6
18 19 29: Hauptbahnhof Süd -5.6 1.6; Holzkirchner Bahnhof; Hermann-Lingg-Straße; Holzapfelstraße; Schrenkstraße; Trappentreustraße; Barthstraße; Am Lokschuppen; Lautensackstraße -10.6 1.6
19 29: Lautensackstraße -10.6 1.6; Agnes-Bernauer-Straße; Fürstenrieder Straße -12.4 1.6
14 19 29: Fürstenrieder Straße -12.4 1.6; Agnes-Bernauer-Platz; Willibaldplatz; Lohensteinstraße; Westbad; Am Knie; Offenbachstraße -15.6 1.6; . -16.2 1.6; . -16.4 1.4; Rathaus Pasing -16.4 1.05; Pasing -16.4 0.5
18: Lautensackstraße -10.6 1.6; Siglstraße; Hans-Thonauer-Straße; Westendstraße -10.6 4; Fachnerstraße; Säulingstraße -10.6 5.6; . -10.6 6; . -11 6.4; Stegener Weg -11.6 6.4; Ammerseestraße -12.9 6.4
14: Fürstenrieder Straße -12.4 1.6; Laimer Platz -12.4 4; Aindorferstraße -12.4 5.1; . -12.4 5.9; Ammerseestraße -12.9 6.4
14 18: Ammerseestraße -12.9 6.4; Senftenauerstraße; Gondrellplatz -14.9 6.4
16 17 18: Karlsplatz (Stachus) -1.6 1.6; Sendlinger Tor -1.25 1.95; Müllerstraße -0.65 2.55
27 28: Karlsplatz (Stachus) -1.6 1.6; Sendlinger Tor -1.25 1.95
16 17: Müllerstraße -0.65 2.55; . -0.4 2.8; . 0.2 2.8; Reichenbachplatz 1.1 1.9
16: Reichenbachplatz 1.1 1.9; . 1.6 1.4; . 2 1; Isartor 2 0.85
17: Reichenbachplatz 1.1 1.9; . 1.6 1.4; Isartor 2.1 1.4
18: Müllerstraße -0.65 2.55; . -0.4 2.8; Fraunhoferstraße 0.4 3.6; . 1.8 5; Eduard-Schmid-Straße 2.3 5; Mariahilfplatz 3.4 5; Ostfriedhof 4.5 5; St.-Martins-Platz 5.8 5; . 6.5 5; Werinherstraße 7 5.5; . 7.4 5.9; Giesing 7.4 6.4; Chiemgaustraße 7.4 7.5; Schwanseestraße 7.4 8.6
27 28: Karlsplatz (Stachus) -1.6 1.6; . -2.5 0.7; Ottostraße -2.5 -1.7; Karolinenplatz; Pinakotheken; Schellingstraße; Nordendstraße; Elisabethplatz; Kurfürstenplatz -2.5 -7.6
28: Kurfürstenplatz -2.5 -7.6; . -2.5 -8; Clemensstraße -2.5 -8.5
12: Kurfürstenplatz -3.1 -8; . -2.5 -8; Clemensstraße -2.5 -8.5
12 28: Clemensstraße -2.5 -8.5; Karl-Theodor-Straße -2.5 -9.2; Scheidplatz -2.5 -10
27: Kurfürstenplatz -2.5 -7.6; . -2.5 -8; . -3.1 -8; Hohenzollernplatz -4 -8
12: Kurfürstenplatz -3.1 -8; Hohenzollernplatz -4 -8
12 27: Hohenzollernplatz -4 -8; Nordbad -5 -8
12: Nordbad -5 -8; . -5.4 -8; Barbarastraße -6.4 -7; Infanteriestraße -7.4 -6; Leonrodplatz -8.45 -4.95; Fasaneriestraße -8.95 -4.45; . -9.2 -4.2; Albrechtstraße -9.7 -4.2; Rotkreuzplatz -10.5 -4.2; . -10.8 -4.2; . -11.1 -4.5; Volkartstraße -11.1 -5.1; . -11.1 -5.7; . -11.4 -6; Neuhausen -11.6 -6; Renatastraße; Hubertusstraße; Romanplatz -13.4 -6
27: Nordbad -5 -8; . -5.4 -8; . -5.625 -8.225; Herzogstraße -5.625 -8.6; Ackermannstraße; Gartenstraße; Petuelring -5.625 -10
12: Scheidplatz -2.5 -10; . -2 -10.5; Kölner Platz -1.2 -10.5; . -0.4 -10.5; . 0 -10.9; Parzivalplatz 0 -11.2
23: Münchner Freiheit 0 -8.9; Potsdamer Straße 0 -9.6; . 0 -10.9; Parzivalplatz 0 -11.2
12 23: Parzivalplatz 0 -11.2; Schwabinger Tor; Am Münchner Tor; Anni-Albers-Straße; Domagkstraße; Schwabing Nord 0 -16.2
21: Karlsplatz (Stachus) -3.1 -1; . -4.5 -1; Hauptbahnhof Nord -5 -1.5
20 29: Karlsplatz (Stachus) -3.1 1.6; . -2.85 1.35; . -2.85 -0.75; . -3.1 -1; . -4.5 -1; Hauptbahnhof Nord -5 -1.5
19: Karlsplatz (Stachus) -3.1 -1; . -4.5 -1; . -4.6 -1; . -5 -0.6; Hauptbahnhof (U, Tram) -5 0.72
19 21: Karlsplatz (Stachus) -3.1 -1; Lenbachplatz -1.2 -1; Marienplatz (Theatinerstraße) -0.4 -1; Nationaltheater; Kammerspiele; Maxmonument 2 -1; Maximilianeum 2.6 -1; Max-Weber-Platz 3.2 -1
21: Max-Weber-Platz 3.2 -1; . 3.8 -1; . 4.2 -1; Flurstraße 5 -1; Grillparzerstraße 6.6 -1; Einsteinstraße; Vogelweideplatz; Riedenburger Straße 9 -1; . 10.4 -1; . 11 -0.4; Berg am Laim 11 0
16: Isartor 2 0.85; Mariannenplatz 2 -0.55; Maxmonument 2 -1; Lehel 2 -2; Nationalmuseum/Haus der Kunst; Paradiesstraße; Tivolistraße 2 -5; . 2 -6; . 2.4 -6.4; Mauerkircherstraße 2.8 -6.4; Herkomerplatz 3.8 -6.4
16 17: Herkomerplatz 3.8 -6.4; Effnerplatz 4.6 -6.4; Arabellastraße; Arabellapark/Klinikum Bogenh. 6 -6.4; Cosimabad 6.9 -6.4; . 7.1 -6.4; . 7.5 -6.8; Schlösselgarten 7.5 -7.4; Prinz-Eugen-Park; Taimerhofstraße; Regina-Ullmann-Straße; Fritz-Meyer-Weg; St. Emmeram 7.5 -12
17: Herkomerplatz 3.8 -6.4; . 3.6 -6.4; . 3.2 -6; Bundesfinanzhof 3.2 -5.5; Sternwartstraße; Holbeinstraße; Friedensengel/Villa Stuck 3.2 -2.9; Max-Weber-Platz 3.2 -1; Wiener Platz 3.2 -0.55; Am Gasteig 3.2 0.5; . 3.2 1; . 2.8 1.4; Deutsches Museum 2.6 1.4; Isartor 2.1 1.4
19: Max-Weber-Platz 3.2 -1; . 3.8 -1; . 4.2 -1; . 4.7 -0.5; Wörthstraße 4.7 -0.4; . 4.7 0.5; . 5.1 0.9; Ostbahnhof 6 0.9; Haidenauplatz 7.6 0.9; . 8 0.9; . 9 1.9; Ampfingstraße 9.4 1.9; Schlüsselbergstraße; Baumkirchner Straße; Mutschellestraße 13.2 1.9; . 15.6 1.9; . 16 2.3; Kreillerstraße 16 3; St.-Veit-Straße 16 4.6
19 25: Max-Weber-Platz (Johannispl.) 3.8 -1; . 4.2 -1; . 4.7 -0.5; Wörthstraße 4.7 -0.4
25: Max-Weber-Platz 3.2 -1; . 3.8 -1; . 4.2 -1; . 4.7 -0.5; Wörthstraße 4.7 -0.4
19: Riedenburger Straße 9 -1; . 10.4 -1; . 11 -0.4; Berg am Laim 11 0
19: Grillparzerstraße 6.6 -1; . 7.6 0; Haidenauplatz 7.6 0.9
27: Fraunhoferstraße 0.4 3.6; . 1.8 5; Eduard-Schmid-Straße 2.3 5
25: Max-Weber-Platz 3.2 -1; Max-Weber-Platz (Johannispl.) 3.8 -1; . 4.2 -1; . 4.7 -0.5; Wörthstraße 4.7 -0.4; . 4.7 0.5; Rosenheimer Platz 4.7 1.7; Regerplatz 4.7 3.3; Carl-Amery-Platz 4.7 4.1; . 4.7 4.8; Ostfriedhof 4.5 5; Silberhornstraße 3.5 6; Tegernseer Landstraße; Wettersteinplatz 0.75 8.75; Kurzstraße; Südtiroler Straße; Tiroler Platz; Authariplatz; Theodolindenplatz; Klinikum Harlaching; Menterschwaige; Großhesseloher Brücke; Schilcherweg; Grünwald, Bavariafilmplatz; Grünwald, Robert-Koch-Straße; Grünwald, Parkplatz; Grünwald, Ludwig-Thoma-Straße; Grünwald, Derbolfinger Pl. -7.5 17
"""


# Reihenfolge der Linien im Bündel, abgemessen in den amtlichen Netzplänen 2027 des MVV (Schnellbahn und Tram).
# "Halt; Halt; …: Linien" von links nach rechts, in Richtung der genannten Halte gesehen. R = Regionalzug.
# Was hier nicht steht, ordnet die Karte selbst so, dass sich möglichst wenig kreuzt
# Die 29 (ab 25.01.2027) steht in keinem Tramplan, sie liegt neben der 19
BUNDLES = """
Pasing; Laim; Hirschgarten; Donnersbergerbrücke; Hackerbrücke; München Hbf; Karlsplatz (Stachus); Marienplatz; Isartor; Rosenheimer Platz; Ostbahnhof; Leuchtenbergring; Berg am Laim: S1 S2 S3 S4 S5 S6 S8 R S7
Laim; Obermenzing: S2 S1
Laim; Moosach: S2 S1
Westkreuz; Lochham: R S6 S8 S5
Pasing; Leienfelsstraße: R S8 S6 S5 S4
Westkreuz; Neuaubing: R S6 S8 S5
Neuaubing; Freiham; Harthaus; Germering, Germering-Unterpfaffenhofen; Geisenbrunn; Gilching-Argelsried; Neugilching; Weßling: S8 S5
Ostbahnhof; St.-Martin-Straße; Giesing; Fasangarten: R S5 S3
Berg am Laim; Trudering; Gronsdorf; Haar; Vaterstetten; Baldham; Zorneding: S4 S6 R
Heimeranplatz; Harras; Mittersendling; Siemenswerke; Solln; Großhesselohe, Isartalbahnhof; Pullach; Höllriegelskreuth: S7 S20
Münchner Freiheit; Giselastraße; Universität; Odeonsplatz; Marienplatz; Sendlinger Tor; Goetheplatz; Poccistraße; Implerstraße: U6 U3
Westendstraße; Heimeranplatz; Schwanthalerhöhe; Theresienwiese; Hauptbahnhof (U, Tram); Karlsplatz (Stachus); Odeonsplatz; Lehel; Max-Weber-Platz: U4 U5
Hauptbahnhof (U, Tram); Sendlinger Tor; Fraunhoferstraße; Kolumbusplatz: U2 U8 U1 U7
Olympia-Einkaufszentrum; Georg-Brauchle-Ring; Westfriedhof; Gern; Rotkreuzplatz; Maillingerstraße; Stiglmaierplatz; Hauptbahnhof (U, Tram): U2 U8 U1 U7
Olympiazentrum; Petuelring; Scheidplatz: U3 U8
Scheidplatz; Hohenzollernplatz; Josephsplatz; Theresienstraße; Königsplatz; Hauptbahnhof (U, Tram): U2 U8 U1 U7
Kolumbusplatz; Silberhornstraße; Untersbergstraße; Giesing; Karl-Preis-Platz; Innsbrucker Ring: U2 U8
Innsbrucker Ring; Michaelibad; Quiddestraße; Neuperlach Zentrum: U5 U8
Flughafen, Besucherpark; Flughafen München: S1 S8
Karlsplatz (Stachus); Ottostraße; Karolinenplatz; Pinakotheken; Schellingstraße; Nordendstraße; Elisabethplatz; Kurfürstenplatz: 27 28
Kurfürstenplatz; Clemensstraße; Karl-Theodor-Straße; Scheidplatz: 28 12
Nordbad; Hohenzollernplatz; Kurfürstenplatz: 12 27
Parzivalplatz; Schwabinger Tor; Am Münchner Tor; Anni-Albers-Straße; Domagkstraße; Schwabing Nord: 12 23
Westfriedhof; Borstei; Olympiapark West; Heideckstraße; Leonrodplatz; Hochschule München (Lothstr.); Sandstraße; Stiglmaierplatz; Karlstraße; Hauptbahnhof Nord: 21 20 29
Romanplatz; Kriemhildenstraße; Steubenplatz; Briefzentrum; Burghausener Straße; Donnersbergerstraße; Marsstraße; Deroystraße; Hackerbrücke; Hopfenstraße; Hauptbahnhof Nord: 16 17
Hauptbahnhof Nord; Hauptbahnhof (U, Tram): 20 19 29 16 17
Hauptbahnhof (U, Tram); Hauptbahnhof Süd: 20 19 29 16 17
Hauptbahnhof (U, Tram); Karlsplatz (Stachus): 20 16 17 18
Hauptbahnhof Süd; Karlsplatz (Stachus): 20 16 17 18
Karlsplatz (Stachus); Sendlinger Tor: 16 17 18 28 27
Sendlinger Tor; Müllerstraße: 16 17 18
Müllerstraße; Reichenbachplatz; Isartor: 16 17
Herkomerplatz; Effnerplatz; Arabellastraße; Arabellapark/Klinikum Bogenh.; Cosimabad; Schlösselgarten; Prinz-Eugen-Park; Taimerhofstraße; Regina-Ullmann-Straße; Fritz-Meyer-Weg; St. Emmeram: 16 17
Lautensackstraße; Am Lokschuppen; Barthstraße; Trappentreustraße; Schrenkstraße; Holzapfelstraße; Hermann-Lingg-Straße; Holzkirchner Bahnhof; Hauptbahnhof Süd: 29 19 18
Pasing; Rathaus Pasing; Offenbachstraße; Am Knie; Westbad; Lohensteinstraße; Willibaldplatz; Agnes-Bernauer-Platz; Fürstenrieder Straße: 29 19 14
Gondrellplatz; Senftenauerstraße; Ammerseestraße: 14 18
Hauptbahnhof Nord; Karlsplatz (Stachus): 21 19 20
Karlsplatz (Stachus); Lenbachplatz; Marienplatz (Theatinerstraße); Nationaltheater; Kammerspiele; Maxmonument; Maximilianeum; Max-Weber-Platz: 21 19
Max-Weber-Platz; Max-Weber-Platz (Johannispl.); Wörthstraße: 21 19 25
Max-Weber-Platz; Flurstraße: 21 19 25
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
    """Stationen {Name: (x, y)}, Knicke {(Linie oder "", Name, Name): [(x, y), …]}, Tramhalte {(Linie, Name): (x, y)}
    und Strecken ohne Fahrten [([Linie, …], [Name, …])]"""
    pos, bends, tram = {}, {}, {}
    for chain in (CHAINS.strip() + "\n" + REGIO.strip()).splitlines():
        bends.update({("", a, b): m for (a, b), m in spread(chain, pos).items()})
    per_line = {}
    for row in (EIGEN.strip() + "\n" + TRAM.strip()).splitlines():
        lines, chain = row.split(":", 1)
        for line in lines.split():
            bends.update({(line, a, b): m for (a, b), m in spread(chain, per_line.setdefault(line, {}), line).items()})
    static = []
    for row in OHNE_FAHRTEN.strip().splitlines():
        lines, chain = row.split(":", 1)
        bends.update({("", a, b): m for (a, b), m in spread(chain, pos).items()})
        names = [n for n in (" ".join(x for x in part.split() if not x.replace("-", "").replace(".", "").isdigit()) for part in chain.split(";")) if n and n != "."]
        static.append((lines.split(), names))
    for line, p in per_line.items():
        for n, xy in p.items():
            tram[line, n] = xy
            pos.setdefault(n, xy)
    return pos, bends, tram, static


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
        # Maßstab der Umgebung: wie weit liegen die nächsten festen Halte im Plan und wirklich auseinander?
        pairs = sorted(math.dist(p, q) / math.dist(k, l) for i, (_, k, p) in enumerate(near) for _, l, q in near[:i] if math.dist(k, l) > 300)
        zoom = pairs[len(pairs) // 2] if pairs else scale
        zoom = min(max(zoom, scale * (1.3 if far < 6000 else 1.6)), scale * 4)
        x, y = (sum(a * (p[c] + (g[c] - k[c]) * zoom) for a, (_, k, p) in zip(w, near)) / sum(w) for c in (0, 1))
        out[n] = (round(x, 2), round(y, 2))
    return out

