# CLAUDE.md – esp32-mvv-abfahrt

Abfahrtstafel für den Münchner Verkehrsverbund (MVV) auf dem LILYGO T-Display-S3.

Der vollständige Auftrag steht in [`STARTAUFTRAG.md`](STARTAUFTRAG.md). Diesen Stand nach jedem Schritt aktualisieren.

## Stand (27.12.2026): Version 1.6 (Gleise auf der Karte) fertig gebaut und veröffentlicht, noch nicht am Gerät getestet
Anzeige, Auswertung, Firmware, Weboberfläche, Demo, Projektseite und automatischer Bau sind da.
Geprüft am PC: Tests, echte Abfragen beider Quellen, Webseiten in Chromium. **Offen:** Test am Board durch den Nutzer.
Jeder Push auf `main` veröffentlicht.

### Aufbau
- `firmware/core/`: Zeichnen (`tafel`, `draw`, `colors`), Auswertung (`parse`), Zeit (`zeit`), Einstellungen (`settings.h`). Kein Arduino.
- `firmware/`: drei Tasks. Zeichnen in `loop` (Kern 1), `web.cpp` mit WLAN und `feed.cpp` mit Abfragen (Kern 0).
  Auf `tafel` nur mit `Lock` zugreifen (`app.h`), WLAN-Funktionen (`net.h`) nur aus dem Web-Task.
- `emu/`: WebAssembly und **erfundene** Beispieldaten (`demo.cpp`). `web/`: Einstellungsseite, Mock, Projektseite (`projekt.html`).
- `firmware/webpage.h`, `mappage.h`, `mapdata.h`, `core/live_bus.h`, `certs.h`, `core/fonts.h` und `docs/img/` sind erzeugt (`tools/gen_pages.py`, `make_certs.py`, `make_font.py`,
  `make_images.py`). Nach Änderungen an `web/index.html`, `web/sim.js`, `web/karte.html` oder den Kartendaten `gen_pages.py` laufen lassen und mit committen, sonst schlägt der Bau fehl.
- Tests: `bash tests/run.sh`. Alles bauen: `bash tools/build_web.sh`.

### Entscheidungen
- **Datenquelle MVV-EFA unter `/ng/`**, nicht `/mobile/` wie im Startauftrag: `/mobile/` brauchte im Dezember 2026 rund 14 s und
  lieferte keine Echtzeit, `/ng/` etwa 1 s mit Echtzeit. 30 Abfahrten sind 50 bis 80 KB.
- MVG ist umschaltbare Reserve. Ihr Impressum duldet maßvolle private, nicht kommerzielle Nutzung (kein Data-Mining).
  Für EFA gibt es keine ausdrückliche Regel. **TRIAS** ist beim MVV erst „demnächst“ verfügbar (geschlossene Beta), das alte PDF
  mit den Bedingungen ist nicht mehr abrufbar. Sobald TRIAS offen ist: als dritte Zeile in `SOURCES` (`parse.cpp`) ergänzen.
- Echtzeit in der Demo geht nicht: Die Server erlauben keine Abfragen von fremden Seiten (CORS). Haltestellen, Linien und Takte
  der Demo kommen aus den offenen MVV-Daten (`web/haltestellen.json`, erzeugt mit `tools/make_demo_stops.py`, nach Fahrplanwechsel erneuern).
- **Eindeutige Ziele (Wunsch des Nutzers):** Im GTFS steht oft nur „Hauptbahnhof“ oder „Rathaus“. `tools/ziele.py` nimmt dann den letzten Halt samt Ort (RE22: „Regensburg Hbf“), für Demo und Karte. Das Gerät bekommt
  von der EFA schon volle Namen.
- **In meiner Nähe:** Browser geben den Standort nur https-Seiten. Das Gerät (http) führt darum über `naehe/` auf der Projektseite
  (`web/naehe.html`) und bekommt die Auswahl per Adresse zurück; ein Einmal-Kennwort im Browser verhindert untergeschobene Links.
- **Fahrplankarte** (`web/karte.html`, Daten `web/karte-daten.json` aus `tools/make_map.py`): S-Bahn, U-Bahn, Tram und Regio nach
  Fahrplan, taggenau bis 31.03.2027, danach eine frühere Woche mit Hinweis. **Nach jedem Fahrplanwechsel neu erzeugen.** Dem MVV-Datensatz fehlen
  die Gegenrichtung der S5 sowie RB32, 41, 42, 47, 60, 63, 67, 69, 73, 77 und RE62. Keine fremden Kartenbilder. Nur der **Streckenplan**, keine geografische Ansicht
  (Wunsch des Nutzers, außer die Umlandpläne kämen dazu). Unten führt ein Link zur Echtzeitkarte der S-Bahn (nicht oben).
  Linien laufen gerade: Jede behält auf gerader Strecke ihre Spur (`lanes` in `karte.html`). Die Reihenfolge der Linien im Bündel ist in den amtlichen Plänen abgemessen (`BUNDLES`), nicht selbst ausgedacht (Wunsch des Nutzers). Alle Tramlinien am 26.12.2026 mit dem Tramplan verglichen; nur die 29 (ab 25.01.2027) steht dort nicht und liegt neben der 19. Die Innenstadt ist im Aufbau an den Tramplan angelehnt (Hauptbahnhof, Karlsplatz, Kurfürstenplatz), 27 und 28 sind gemeinsam ein Strich.
  U- und S-Bahn am 26.12.2026 mit dem Plan M bis 5 verglichen: U7 und U8 zweifarbig gestreift, Strich der S8 gelb (nur das Schild ist schwarz). Das Plan-Layout in `tools/karte_plan.py` folgt auf Wunsch des Nutzers dem Aufbau des MVV-Plans (wo eine Linie waagerecht, senkrecht oder schräg läuft). Abstände und Maße sind eigene: Der Plan ist geschützt, nicht maßgenau nachzeichnen. Keine Gegenkurven vor Bögen und keine unnötigen Überlappungen (Wunsch des Nutzers): Der Bogen setzt am Schnittpunkt der versetzten Geraden an (`rest`, `note` in `drawBase`). Halte in Kurven sitzen auf dem Bogen (`mids`), Namen meiden Linien. An Knoten hat jedes Linienpaar wie im Plan einen eigenen Halt (`EIGEN` in `karte_plan.py`: Hauptbahnhof, Karlsplatz, Sendlinger Tor), `gangways` verbindet sie mit Stegen. Haltebalken liegen nur in 45-Grad-Schritten (Wunsch des Nutzers). S3 und S5 fahren am Ostbahnhof wie im Plan zurück nach Westen und dann im Bogen nach Süden (`back` in `lanes`).
  Tarifzonen als Ringe zuschaltbar (Zone je Halt aus der MVV-Liste, dazwischen Flächen mit 45-Grad-Ecken).
  Tramhalte dürfen neben dem gleichnamigen Bahnhof liegen, je Linie eigene Ketten in `TRAM`. Züge sind halbtransparent. Trams sind dünner als U- und S-Bahn (`TRAM_W`, Wunsch des Nutzers).
  Reihenfolge: U-Bahn, S-Bahn, Tram, Regio, als Zeichen S, U, Tram, R statt Textknöpfen (Wunsch des Nutzers, nur auf
  der Karte; nachgezeichnet). Linien laufen durch und haben runde Bögen, Nummernschilder überdecken sich nie (Wunsch des Nutzers).
- **Namen und Pfeile (Wunsch des Nutzers):** Halte einer geraden Strecke haben ihre Namen alle auf derselben Seite, waagerecht mittig am Halt; wird es eng, zweizeilig und
  kleiner (`rows`, `SIDE` in `layoutText`). Pfeile stehen in Schleifen von Bus und Tram, die nur in einer Richtung befahren werden (`oneWay`). Sie unterbrechen die Linie und haben deren Farbe, wie die Nummern. Sie stehen nur, wo sie nichts verdecken. Buslinien auf einem Strich immer alle
  ausschreiben, kleiner oder mehrzeilig, kein „+1“. Auf Bus- und Nachtkarte sind alle
  Bahnhöfe groß, reine Regionalbahnhöfe fett (Füssen). `make_map.py` ist mit festem Hash-Startwert wiederholbar.
- **Karte auch im Gerät** (Wunsch des Nutzers): unter `/karte/` aus dem Flash (rund 340 KB gepackt, `DEVICE` in `karte.html`), Kurzlinks im Menü von Gerät und Projektseite.
  Läuft ohne Internet, neue Fahrplandaten kommen nur mit einem Firmware-Update. Linien sind deckend wie im amtlichen Plan, bei ausgeschalteten Zonen bleiben dünne graue Grenzen (Wünsche des Nutzers).
- **Fahrzeuge fahren auf der gezeichneten Linie**, auch in Bögen, und stehen zur Fahrplanzeit am gezeichneten Halt (Wunsch des Nutzers): `track` baut den Weg aus `geo` (Teilstücke, Bögen und
  Haltebalken aus `drawBase`). Nennt der Fahrplan nur die Abfahrt, kommt das Fahrzeug etwas früher an und hält sichtbar (`come`).
  Auch der Richtungspfeil wandert auf dem Weg vor dem Schild her (`ahead`). Seltene Fahrten ohne eigene Linie (RE4, RE23) folgen der Linie, die ihren Weg am längsten teilt (`drawn`).
- **Infotafel (Wünsche des Nutzers):** Bei einem Fahrzeug öffnet sie am aktuellen Halt, nach oben gescrollt stehen alle Halte seit dem Start (`show`). Ziele beginnen alle in derselben Spalte. Danach steht bei S-Bahn und Regio das Gleis, ganz hinten die Uhrzeit: überall das geplante (GTFS, sechstes Feld der Muster; fehlt bei manchen kleinen
  Bahnhöfen), am Gerät das aktuelle, ein Gleiswechsel rot. Der Hauptbahnhof heißt „München Hauptbahnhof“ statt „Hbf“ (`long`), auf der Karte „Hauptbahnhof“, bei Enge zweizeilig, nur im Notfall „Hbf“.
- **Tarifzonen (Wünsche des Nutzers):** Nummern liegen nur auf freien Stellen im eigenen Ring (`zoneTags`: keine Linien, Halte, Namen, Gewässer), bei wenig Platz kleiner. Ausgeschaltet bleiben alle Ringe dünn
  grau. Auf „U, S, Tram“ nur M und 1 bis 5 (`zoneCount`), weiter fährt keine S-Bahn.
- **Hinweis oben (Wunsch des Nutzers):** Texte auf höchstens drei Handyzeilen halten (`TAIL`, `note_`). `reserve` hält den Platz für den längsten frei, damit beim Umschalten nichts springt.
- **Antippen:** Auch der Name einer Haltestelle öffnet ihre Abfahrten, nicht nur der Punkt (`tap`, Wunsch des Nutzers).
- **Regiokarte ohne namenlose Punkte** (Wunsch des Nutzers): In der Übersicht nur wichtige Bahnhöfe mit Namen (`far`), die übrigen beim Hineinzoomen.
- **Regio- und Buskarte zeigen das Netz der ganzen Woche** (`load`, `weekly`), die anderen Karten das des Tages: Die RB58 fährt sonntags nur Holzkirchen – Rosenheim. Was heute nicht fährt, ist grau (`idle`, Wunsch des Nutzers). Express- und Regionalbusse halten
  außerhalb Münchens nur einmal je Ort, auch wo es Stadtbushalte gibt (Dachau). Einzelne Linienenden zielen genau auf den Haltepunkt (`ending`).
- **Abgeschaltete U-Bahn, S-Bahn und Tram** bleiben auf der Karte „U, S, Tram“ als blasse graue Linien stehen, ohne Halte und Nummern (Wunsch des Nutzers, `pale`).
- **Start ist Zone M** (Wunsch des Nutzers), Rest über Zoom.
  **Vier Karten, Auswahl im Seitenmenü** (Wunsch des Nutzers; Menü, Sprache und Darstellung wie auf der Projektseite, CSS aus `web/index.html`; das Menü ist
  überall gleich aufgebaut: Sprache, Darstellung, Abschnitte, Fahrplankarte, Seiten, siehe unten) in dieser Reihenfolge (Wunsch des Nutzers;
  `VIEWS` in `karte.html`): „U, S, Tram“ (Regio blass darunter), „Regio“ (`?karte=regio`, Planfarben, Start mit dem MVV-Gebiet, S-Bahn blass),
  „Nacht“ (`nacht`: Nachtbus und Nachttram), „Bus“ (`bus`: Stadt- und MetroBus 50 bis 199, ExpressBus, Umland). Bei Nacht und Bus liegt das Bahnnetz
  blass darunter. Bus zeigt Nummern erst beim Hineinzoomen. Busse stehen in `web/karte-busse.json`
  (lädt erst mit der Bus- oder Nachtkarte). `tools/karte_bus.py` ordnet sie an: 45 Grad, keine spitzen Winkel, richtige Isarseite. Je Busart ein
  gemeinsamer Strich. Fremde Busse meiden dieselbe Gerade (`overlap`). Halte fast am Knick rücken genau darauf, sonst bekäme der Bogen eine Delle. Linien laufen auf gleicher Höhe gerade in einen Halt, ohne kleine Stufe davor (`STUFE`, Wunsch des Nutzers, Muster Frankfurter Ring). Gleichnamige Orte und Halte (St. Alban, Emmering) trennt `make_map.py` nach Entfernung. In der Übersicht zuerst die wichtigen Orte, die übrigen beim Hineinzoomen (`far`, `outer`, `titled`, Wunsch des Nutzers). Im Umland ein Punkt je Gemeinde (8.000 Einzelhalte waren unlesbar und zu langsam). Zonen, Fahrzeuge und Umland sind grau, eingeschaltet dunkelgrau (Wunsch des Nutzers). Der Knopf „Fahrzeuge“ blendet
  die Fahrzeuge aus. Liniennummern stehen immer längs in der Linie und unterbrechen sie (`labels`, `inline`), Schilder haben nur Fahrzeuge (Wunsch des Nutzers, damit man Zug und Linie unterscheidet). Farben, gemeinsame Striche und Reihenfolge der Regionalzüge stammen aus dem
  amtlichen Plan M bis 14 (`REGIO_FARBEN`, `REGIO_BUNDLES`). Der Zug nach Hof heißt im Datensatz RE23, im Plan RE2.  Regiozüge haben im Umland ein eigenes Layout (`REGIO`).
  Tarifzonen M bis 14; was der Haltestellenliste fehlt, steht in `ZONEN` (aus dem Plan M bis 14). `OHNE_FAHRTEN`: Strecken, die im GTFS fehlen, gestrichelt
  ohne Züge. Gestrichelt sind auch Abschnitte von S-, U-Bahnen und Trams, die unter zwölf Stunden am Tag befahren werden (`dashed`). Isar und Seen (`ISAR`, `LAKES`) sind selbst entworfen.
  Die U5 nach Pasing ist als im Bau gestrichelt eingezeichnet (Wunsch des Nutzers, ohne Eröffnungsjahr: Quellen widersprechen sich). Liniennummern und Namen
  rechnet `layoutText` für die ganze Karte aus, damit sie beim Verschieben nicht springen. `fresh` lädt die Seite neu, wenn eine neuere Fassung online ist.
- **Barrierefreiheit zurückgestellt: vor der Umsetzung den Nutzer fragen.** Idee: nur beim Antippen eines Halts zeigen. Steht nicht im GTFS, nur in den PDFs.
- **Abgleich mit allen 47 Netzplänen des MVV (26.12.2026):** es fehlen noch Barrierefreiheit, Verstärker (E) und die Ortsnetze der Stadtbusse im Umland.
  **Rufbusse (AST, FLEXlinie) nicht auf der Karte zeigen** (Wunsch des Nutzers).
- **Ostallgäu und Kaufbeuren** kommen am 1.1.2027 in den MVV. In der Haltestellenliste des MVV fehlen sie noch großteils, der Fahrplan (GTFS) kennt sie schon: `make_demo_stops.py` nimmt Name
  und Lage von dort, `make_map.py` ordnet die Halte der nächsten Gemeinde zu (`GEMEINDEN`). Sobald die MVV-Liste vollständig ist, reicht ein neuer Lauf beider Skripte.
- **S-Bahn live:** ginge nur über geOps (`developer.geops.io`). Persönlicher Testschlüssel per E-Mail an support@geops.io, Einsatz auf einer
  öffentlichen Seite muss geOps erlauben. Bis dahin nur ein Link zur Karte der S-Bahn München.
- **Live auf der Karte im Gerät (seit 1.3 U-Bahn, S-Bahn, Tram und Regio, seit 1.4 Busse):** Lage = Fahrplan plus Verspätung, kein GPS. `core/live.cpp` fragt die MVV-EFA in zwei Stufen:
  Abfahrtslisten an 31 Knoten (`LIVE_NODES`) verraten die Fahrten mit ihrer Fahrtnummer (`tripCode`, steht nicht im GTFS), danach liefert der **Fahrtverlauf** (`XML_TRIPSTOPTIMES_REQUEST`) je Fahrt
  die Verspätung an allen Halten. Gefragt wird nur bei offener Karte, nur nach Fahrzeugen im Bild, eine Abfrage nach der anderen; die Abfahrtstafel geht vor. `/api/live` (POST: `g` Verkehrsmittel, `v` Fahrten
  im Bild) gibt den Stand an `karte.html` (`matchLive`, `late`). **Fallen:** Den Fahrtverlauf ohne `version=` abfragen, sonst ist er leer. In Abfahrtslisten steht nach der Abfahrt pauschal
  „Plan minus 1 Sekunde“, das ist keine Messung. Nach der Ankunft löscht der Server seine Werte. Nach einem Fahrplanwechsel die Knoten prüfen (`gen_pages.py` meldet unbekannte Namen).
  **Reihenfolge (Wunsch des Nutzers):** U-Bahn, S-Bahn, Regio, Tram, Bus (`next`). Ist die offene Karte fertig, lädt das Board die übrigen im Hintergrund, auch noch 15 Minuten nach dem Schließen (`LIVE_BACK_S`).
  Alle Abfragen kommen gzip-gepackt (rund ein Fünfzehntel der Bytes), `core/gunzip.cpp` entpackt sie.
  **Busse:** Von selbst live sind nur Stadt-, Metro- und Nachtbusse und zweistellige ExpressBusse (`wanted`). Im Umland gilt der Fahrplan, bis man einen Bus antippt, dann lädt seine Linie (Wunsch des
  Nutzers, höchstens vier Linien). Jede Busfahrt hat in `karte-busse.json` einen Knoten samt Abfahrt dort (`knoten`, aus `make_map.py`; Kennungen in `core/live_bus.h`), weil das Umland auf der Karte zu Orten
  zusammengefasst ist. Die Karte nennt dem Board nur die Knoten unerkannter Busse im Bild mit Zeitspanne (`n`), das Board schickt nur Neues (`s`).
  Ein Bus kommt an mehreren Knoten vorbei: Er steht darum je Knoten in der Tabelle (`same`, `copyRun`), den Fahrtverlauf teilen sich die Einträge. Nachtkarte am 28.12.2026 um 1:40 Uhr mit echten Daten geprüft.
  Die öffentliche Karte ist sonst dieselbe Seite, bleibt aber beim Fahrplan: Browser dürfen EFA nicht abfragen (CORS), und für eine Weitergabe der EFA-Daten gibt es keine ausdrückliche Erlaubnis.
  Andere Quellen am 27.12.2026 geprüft: MVG bei Regiozügen schlechter, TRIAS weiter geschlossen, DEFAS nur mit Vertrag, DB Timetables bräuchte einen eigenen Schlüssel.
- **Aufzüge und Rolltreppen (MVG Zoom):** `https://www.mvg.de/.rest/mvgZoom/api/stations` liefert den Live-Zustand (235 KB, `efaId` = Haltestellennummer), aber
  ohne CORS. Die Karte verlinkt darum nur; das Board könnte es selbst abfragen (noch nicht gebaut).
- Zwei Ansichten, **Dunkelblau** und **Schwarz**, keine hellen (Wunsch des Nutzers). Je Spalte immer eine feste Schriftgröße,
  lange Ziele laufen durch (Wunsch des Nutzers).
- **Raleway auch auf dem Display** (Wunsch des Nutzers, 30.12.2026), vorher Fira Sans Condensed. Raleway läuft breiter und ist darum kleiner gesetzt (`tools/make_font.py`), sonst passen weniger Ziele ganz in die Zeile.
  Zahlen so groß wie möglich: `N20`/`N24` für Uhr und Minuten mit gleich breiten Ziffern. In die Schilder (44 Pixel) muss „RB87“ passen.
- Linienfarben aus den Netzplänen 2027 des MVV. U7 und U8 diagonal geteilt (links unten nach rechts oben), S8 ohne Rahmen.

## Gemeinsamer Standard (gilt für alle meine ESP-Projekte)

### Hardware: LILYGO T-Display-S3
- ESP32-S3R8, 16 MB Flash, 8 MB PSRAM, 1,9"-LCD ST7789 mit 320×170 Pixeln am 8-Bit-Parallelbus. **Nicht** die AMOLED-, Pro- oder Long-Version.
- Pins:

| Funktion | GPIO |
|---|---|
| Daten D0 bis D7 | 39, 40, 41, 42, 45, 46, 47, 48 |
| WR / RD / DC / CS / RST | 8 / 9 / 7 / 6 / 5 |
| Hintergrundlicht | 38 |
| Display-Strom | 15, muss vor dem Start des Displays HIGH sein |
| Tasten | BOOT = 0, KEY = 14 |
| Akku-Messung | 4 |
| Touch (nur Touch-Version) | SDA 18, SCL 17, INT 16, RST 21 |

- Panel: Breite 170, Offset 35, Farben invertiert, Bustakt 20 MHz. Touch höchstens als Zugabe, alles muss mit den zwei Tasten gehen.

### Meine vorhandenen Projekte als Vorbild
Alle sind öffentlich. Bitte zuerst ansehen und bewährten Code aus den MIT-Projekten übernehmen, statt ihn neu zu erfinden:

| Repository | Was dort abzuschauen ist |
|---|---|
| `H0LZH0LZ/esp32-DigitalRain-Matrix` (MIT) | Schlankster Aufbau: Zeichencode ohne Hardware-Abhängigkeit, derselbe Code als WebAssembly (`emu/`, `tools/build_web.sh`), WLAN mit bis zu 8 Netzen (`FormulaRain/net.*`), Weboberfläche (`web/`, `FormulaRain/web.*`), Demo mit nachgebildeter Schnittstelle (`web/mock-api.js`), LovyanGFX-Konfiguration (`FormulaRain/board.h`, `lgfx_config.h`). Noch nicht am Board getestet. |
| `H0LZH0LZ/esp32-mini-cpu` (MIT) | GitHub Actions für Bau und Veröffentlichung (`.github/workflows/web-flasher.yml`), ESP Web Tools auf Deutsch (`tools/ewt-de/`, `web/ewt/`), Projektseite, Regeln in `CLAUDE.md` |
| `H0LZH0LZ/esp32-textdisplay` | Uhrzeit, Segmentschrift, Demo |
| `H0LZH0LZ/esp32-air-traffic-monitor` (**CC BY-NC-SA 4.0**) | Läuft auf dem Board. Vorbild für Aussehen, Bedienung, Weboberfläche und Projektseite, Protokoll, HTTPS mit Zertifikatsprüfung. **Nur ansehen, keinen Code kopieren:** Er baut auf FlightScnr auf und steht unter dessen Lizenz, die sich nicht mit MIT verträgt. |

Das neue Projekt bleibt trotzdem **eigenständig**: Übernommener Code wird hineinkopiert, es gibt keine Abhängigkeit von einem anderen Repository.

### Firmware
- PlatformIO mit Arduino, feste Versionen. Bewährt sind `espressif32@6.9.0` mit Board `lilygo-t-display-s3` und LovyanGFX 1.3.1.
- Zeichencode vom Rest trennen: Er schreibt in einen RGB565-Bildspeicher (320×170) und kennt weder WLAN noch Arduino. So laufen Board, PC-Tests und Browser-Demo mit demselben Code.
- Netzwerk und Zeichnen dürfen sich nicht blockieren, die Animation muss auch während einer Abfrage flüssig bleiben.
- Schriften mit Umlauten und geglätteten Kanten, nur mit freier Lizenz (z. B. SIL OFL).
- Einstellungen dauerhaft speichern (NVS). Keine Zugangsdaten im Quelltext.
- HTTPS-Zertifikate prüfen, nicht mit `setInsecure()` umgehen.

### Weboberfläche am Gerät
- Ohne bekanntes WLAN öffnet das Gerät ein Setup-WLAN mit Einrichtungsseite unter `http://192.168.4.1`. Bis zu 8 Netze speichern, das stärkste nehmen, Suche nach Netzen in Reichweite, optionales Passwort fürs Setup-WLAN.
- Im Heimnetz erreichbar unter einem Namen mit `.local`.
- Live-Bild des Displays, Status, Einstellungen (wirken sofort und werden gespeichert), Protokoll, Zurücksetzen.
- Zugangsdaten werden nie wieder angezeigt. Für Handys optimiert, Tippflächen mindestens 44 px.

### Projektseite (GitHub Pages)
- Adresse `https://h0lzh0lz.github.io/<repository>/`, gleicher Aufbau und gleiches Aussehen wie meine anderen Projektseiten (Code aus `esp32-mini-cpu`): Kopfleiste, Seitenmenü mit Sprache und Darstellung, aufklappbare Abschnitte, Kacheln, hell/dunkel/automatisch, Schrift Raleway.
- Abschnitte: Projekt, Links & Dokumente, Überblick, Hardware, Installation, Bedienung, Technik, Fehlersuche, Herkunft und Lizenzen.
- **Links & Dokumente** in fester Reihenfolge: Demo (hier danach die Fahrplankarte), GitHub, Schnellstart (PDF), „Installieren“ (Im Browser, Arduino IDE, PlatformIO), „Vorbilder und Quellen“. Die Demo steht nur dort als Kachel, kein eigener Knopf.
- **Schnellstart:** zweiseitige PDFs `docs/Schnellstart.pdf` und `docs/Quick-start.pdf`, Quelle `docs/schnellstart/`, Schrift Raleway. Ändern sich Bedienung oder Einstellungen: Texte dort anpassen und `node tools/make_schnellstart.js` laufen lassen.
- **Querformat ist Standard** (Wunsch des Nutzers): Grundeinstellung, Demo, Bilder und Anleitungen zeigen das Display quer, USB-Buchse rechts, KEY oben, BOOT unten.
- **Board in Demo und README:** Die Demo bekommt es über `web/board.css` (nur dort, nicht in der Firmware). README-Bilder liegen mit Board in `docs/readme/`: Bild in `docs/img/` ändern, dann `python3 tools/make_board_images.py`.
- **Menü der Einstellungsseite in allen Projekten gleich** (Wunsch des Nutzers, nur die Oszi-Uhr darf abweichen): Sprache, Darstellung, dann „Abschnitte“ mit dem Eigenen des Projekts, danach WLAN, Status, Protokoll, Zurücksetzen, zuletzt „Hilfe“ mit dem Link zur Projektseite. **Ausnahme in diesem Projekt** (Wunsch des Nutzers, 27.12.2026): Projektseite, Demo, Gerät und Fahrplankarte haben dasselbe Menü: Sprache, Darstellung, Abschnitte (auf der Karte die der Seite, von der man kommt: `?von=demo`, sonst Projektseite, am Gerät Einstellungen), Fahrplankarte (U, S, Tram · Regio · Nacht · Bus), Seiten (im Netz Projektseite und Demo, am Gerät Projektseite und Einstellungen) statt „Hilfe“.
- **WLAN in allen Projekten gleich:** bis zu 8 Netze, das stärkste zuerst; ist keins erreichbar, öffnet sich das Setup-WLAN von selbst (Passwort einstellbar, das Display zeigt es). Kein Neustart nach Änderungen.
- **Mehrere Boards im selben Netz nummerieren sich** (Wunsch des Nutzers). `names.h/.cpp` ist in allen Projekten dieselbe Datei: `<Name>-1.local`, `-2.local` …, auf `<Name>.local` hört das erste. Änderungen daran in alle Projekte übernehmen; der Test liegt in `esp32-DigitalRain-Matrix/tests/names/`.
- **Board zeichnen:** T-Display-S3 wie auf den Produktfotos: Platine schwarz, blau ist nur der Streifen am Display. Die Zeichnung steckt als SVG in `docs/schnellstart/*.html` und als CSS-Hintergrund der Anzeige auf der Projektseite, von dort kopieren.
- **Tasten am gezeichneten Board** (Wunsch des Nutzers): Auf Projektseite und Demo bedient man BOOT und KEY direkt am gemalten Board, darunter stehen nur zwei Textzeilen und keine Knöpfe. Das macht `tasten.js`, in allen Projekten dieselbe Datei; Änderungen in alle übernehmen. Auf dem Gerät selbst bleiben die Knöpfe, dort ist kein Board gezeichnet.
- **Schnellstart ohne Installationswege:** Schritt 1 verweist nur auf die Links der Projektseite.
- **Links**, die von der Seite wegführen, öffnen einen neuen Tab, Sprünge innerhalb der Seite nicht.
- **Drei Lademöglichkeiten** immer anbieten, in README und Projektseite: im Browser, Arduino IDE, PlatformIO.
- Das ZIP für die Arduino IDE baut `tools/make_arduino.py`. Der Code muss mit Arduino-Core 3.3.x **und** mit dem Core von PlatformIO laufen; GitHub Actions prüft beides.
- **Installation im Browser** mit ESP Web Tools. Bootloader, Partitionen, boot_app0 und Firmware getrennt schreiben (0x0, 0x8000, 0xE000, 0x10000), damit gespeicherte Einstellungen bei einem Update erhalten bleiben.

### Demo-Seite
- Unter `/demo/`: die echte Einstellungsseite des Geräts mit simuliertem Display und den Tasten BOOT und KEY, ohne Board nutzbar.
- Das Display läuft als WebAssembly aus dem unveränderten Zeichencode der Firmware (Zig: `pip install ziglang`, Ziel `wasm32-wasi`).

### Zwei Sprachen
- Deutsch und Englisch für Projektseite, Demo, Weboberfläche, Display-Texte und README (`README.md` und `README.en.md`, gegenseitig verlinkt).
- Umschaltbar im Menü, `?lang=de` und `?lang=en` in der Adresse erzwingen die Sprache. Jede inhaltliche Änderung in beiden Sprachen.
- Code-Kommentare und Commit-Texte auf Deutsch.

### Automatischer Bau und Tests
- GitHub Actions baut bei jedem Push auf `main` Firmware, Demo und Projektseite und veröffentlicht sie.
- Tests am PC ohne Hardware. Vorschaubilder und ein GIF für die README aus dem echten Zeichencode erzeugen.
- Die Webseiten in Chromium prüfen: Handy und Desktop, hell und dunkel, beide Sprachen, keine JavaScript-Fehler.

### Zusammenarbeit
- Antworte auf Deutsch und eher knapp.
- Kleine Schritte: nach jedem lauffähigen Stand committen und mir ein Bild oder die Demo zeigen.
- Ich teste selbst am Board. Schreibe **nie** „am Gerät getestet“, bevor ich es bestätigt habe.
- Dieser Standard kommt in die `CLAUDE.md` des Repositorys, damit er auch in späteren Sitzungen gilt.
- Lizenz MIT, sofern übernommener Code nichts anderes verlangt. Abschnitt „Herkunft und Lizenzen“ mit allen Vorbildern, Bibliotheken, Schriften und Datenquellen.
- Kleine Entscheidungen triffst du selbst und nennst sie kurz. Frage nur, wenn es ohne mich nicht weitergeht.


## Version (gilt für alle ESP-Projekte)
- **Vorne:** `0` = noch nie am Board getestet. Nach dem Test `1` = eigenes Projekt oder `2` = baut auf einem fremden Projekt auf. Umstellen nur, wenn der Nutzer den Test bestätigt hat, die beiden anderen Stellen bleiben dabei. Die Zahl fällt nie zurück, auch wenn später Ungetestetes dazukommt. **Dieses Projekt: `0`, nach dem Test `1`** (eigenes Projekt).
- **Mitte:** größere Änderung, also etwas Neues, das man bemerkt (neuer Stil, neue Ansicht, neue Einstellung). Dafür in der Grundversion `FIRMWARE_VERSION` in `firmware/config.h` die mittlere Stelle um eins erhöhen und die letzte auf `0` setzen. Mehrere Neuerungen, die zusammen hochgeladen werden, zählen einmal.
- **Hinten:** kleinere Änderung (Fehler, Aussehen, Texte). `tools/version.py` zählt sie mit jedem Commit an Code oder Webseite selbst hoch. **Nicht von Hand erhöhen.**
- Im Zweifel ist es eine kleinere Änderung.
- **Nummer sichtbar** (Wunsch des Nutzers): Jede Firmware zeigt ihre Nummer an, auf der Webseite des Geräts unter „Status“ und auf dem Display in der WLAN-Info oder beim Einschalten. Immer `FIRMWARE_VERSION` benutzen, nie eine Zahl von Hand eintragen.
- Commits des automatischen Baus enthalten „neu gebaut“ und zählen nicht. Diese Worte sonst in keiner Commit-Nachricht verwenden.
