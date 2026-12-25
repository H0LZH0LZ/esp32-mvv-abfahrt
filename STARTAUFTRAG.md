# Startauftrag: MVV-Abfahrtstafel (`esp32-mvv-abfahrt`)

Baue mit mir eine Abfahrtstafel für den Münchner Verkehrsverbund (MVV) auf dem **LILYGO T-Display-S3**: S-Bahn, U-Bahn, Tram und Bus der nächsten Haltestelle, mit Echtzeit. Es ist ein neues, eigenständiges Projekt.

**Repository:** `H0LZH0LZ/esp32-mvv-abfahrt` (öffentlich)

## Schon entschieden
- Nur Abfahrten. Die Retro-Uhr ist ein eigenes Projekt.
- **Keine Klappen-Anzeige.** Die Tafel sieht aus wie ein heutiger Anzeiger am Bahnsteig.
- Das MVV-Gebiet hat Vorrang. Andere Verbünde sind höchstens eine spätere Erweiterung.
- Eigener Code, kein Fork.

## Anzeige
- Kopfzeile mit Haltestelle und Uhrzeit, darunter je nach Schriftgröße vier bis fünf Abfahrten.
- Je Zeile: Linie in ihrer MVV-Farbe, Ziel (zu lange Namen sinnvoll kürzen oder ruhig laufen lassen), Gleis, Minuten bis zur Abfahrt.
- Verspätung in Rot, Ausfall deutlich gekennzeichnet, „jetzt“ statt 0 Minuten.
- Die Minuten zählen auch zwischen zwei Abfragen weiter.
- Bei Störung die letzten Daten mit ihrem Alter zeigen, keine leere Tafel. Klare Hinweise für „kein WLAN“, „keine Daten“ und „gerade keine Abfahrten“.

## Datenquellen

| Quelle | Rolle | Was bekannt ist |
|---|---|---|
| **MVV-EFA** | Start | ohne Schlüssel, mit Echtzeit |
| **MVG** | Reserve | `https://www.mvg.de/api/bgw-pt/v3/departures?globalId=…`, ohne Schlüssel. Interne Schnittstelle, kann sich ohne Ankündigung ändern. |
| **TRIAS** | offizieller Weg des MVV | kostenlos mit Nutzungsbedingungen, mehr Aufwand |

**EFA-Abfrage**, so wie sie die Vorlage verwendet (von mir noch nicht geprüft):

```
https://efa.mvv-muenchen.de/mobile/XML_DM_REQUEST
  ?outputFormat=rapidJSON&version=10.4.18.18
  &place_dm=&placeState_dm=&type_dm=stop&name_dm=<Haltestellen-ID>
  &mode=direct&useRealtime=1&limit=20
```

- Benötigte Felder in `stopEvents[]`: `isCancelled`, `departureTimePlanned`, `departureTimeEstimated`, `location.properties.platform`, `transportation.number`, `transportation.disassembledName`, `transportation.destination.name`, `transportation.product.class`. Beim Einlesen nach diesen Feldern filtern, die Antwort ist groß.
- `place_dm` muss leer bleiben.
- **Feste Haltestellen-ID speichern** (Beispiel `de:09162:6`), nicht den Namen: Die Suche nach „München Hbf“ kann laut Vorlage beim Flughafen-Bahnhof landen.
- Die Haltestellensuche für die Weboberfläche läuft bei EFA üblicherweise über `XML_STOPFINDER_REQUEST`. Bitte prüfen.
- Abruf alle 30 Sekunden, nicht öfter. Bei Fehlern den Abstand vergrößern.
- Die Datenquelle als austauschbares Modul bauen, damit ein Wechsel zu MVG oder TRIAS möglich bleibt.

**Rechtliches, vor der ersten Veröffentlichung klären:** Für EFA und MVG haben wir keine klaren Regeln zur Nutzung gefunden. Lies die [TRIAS-Nutzungsbedingungen](https://mvv-muenchen.de/fileadmin/mediapool/02-Fahrplanauskunft/02-Dokumente/opendata/TRIAS_MVV_Nutzungsbedingungen.pdf) und die [Entwicklerseite des MVV](https://www.mvv-muenchen.de/fahrplanauskunft/fuer-entwickler/index.html) und sag mir, welche Quelle wir nehmen sollten. Keine Logos von MVV, MVG oder S-Bahn verwenden und auf der Seite klarstellen, dass es kein offizielles Angebot ist.

**Netzwerk der Umgebung:** `efa.mvv-muenchen.de`, `www.mvg.de`, `www.mvv-muenchen.de` und `mvv-muenchen.de` waren in meiner bisherigen Umgebung nicht freigegeben. Beantrage die Freigabe, sobald du sie brauchst. Bis dahin mit selbst erstellten Beispieldaten arbeiten und sie als solche kennzeichnen.

## Bedienung (Vorschlag)

| Taste | kurz | lang |
|---|---|---|
| BOOT | nächste gespeicherte Haltestelle | WLAN-Info anzeigen, Setup-WLAN öffnen |
| KEY | Filter: alle, S-Bahn, U-Bahn, Tram, Bus | Display dunkel schalten |

## Einstellungen im Browser
- Haltestellen suchen und mehrere speichern, Reihenfolge ändern, automatischer Wechsel
- Filter je Haltestelle: Verkehrsmittel, Linien, Richtungen
- **Fußweg in Minuten:** Abfahrten, die man nicht mehr erreicht, ausblenden oder abdunkeln
- Minuten oder Uhrzeit anzeigen, Schriftgröße, hell/dunkel, Helligkeit, Nachtabschaltung
- Name im Netz: `mvv-abfahrt.local`

## Vorbild
[ttgo-departure-board](https://github.com/johannesmutter95/ttgo-departure-board) (GPL-3.0, für das kleinere T-Display). Interessant sind `TRIAS_BY_ESP_LCD` (EFA), `MVV_ESP_LCD` (MVG) und `docs/api-patterns.md`. Nur zum Nachlesen der Abfragen verwenden und **keinen Code kopieren**, damit unser Projekt MIT bleiben kann. Schwächen dort: ein eigener Sketch je Verkehrsnetz, Haltestellen im Quelltext, Zertifikate werden nicht geprüft.

## Demo
Beispielabfahrten einer Münchner Haltestelle, die herunterzählen und nachrücken, mit Verspätung und Ausfall. Als Beispiel kennzeichnen. Echte Daten nur, wenn der Server Abfragen aus dem Browser zulässt (CORS) und die Bedingungen es erlauben.

## Reihenfolge
1. Vorhandene Projekte ansehen, Grundgerüst und `CLAUDE.md` anlegen.
2. Anzeige mit Beispieldaten entwerfen. Mir zwei Varianten zeigen.
3. Nutzungsbedingungen und Datenquelle klären, Freigabe beantragen, echte Antworten prüfen.
4. Auswertung mit Tests: Verspätung, Ausfall, Mitternacht, Sommerzeit, fehlende Echtzeit, Umlaute.
5. Firmware mit WLAN, Haltestellensuche und Weboberfläche.
6. Projektseite, Demo, READMEs, automatischer Bau. Danach teste ich am Board.

**Fertig ist Version 1**, wenn eine im Browser gewählte Haltestelle echte Abfahrten zeigt, die Demo läuft, sich die Firmware über die Projektseite installieren lässt und alles in beiden Sprachen vorliegt.

**Beginne jetzt mit Schritt 1 und 2.**
