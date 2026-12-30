# MVV-Abfahrtstafel

🇩🇪 **Deutsch** · 🇬🇧 [English](README.en.md)

Abfahrtstafel für den Münchner Verkehrsverbund (MVV) auf dem **LILYGO T-Display-S3**: S-Bahn, U-Bahn, Tram, Bus und Regionalzug deiner Haltestelle, mit Verspätungen und Ausfällen in Echtzeit.

Privates Projekt, **kein offizielles Angebot** von MVV oder MVG. Alle Bilder zeigen erfundene Beispieldaten.

![Abfahrtstafel mit Beispieldaten](docs/readme/tafel.gif)

**[Projektseite mit Installation im Browser](https://h0lzh0lz.github.io/esp32-mvv-abfahrt/?lang=de)** · **[Demo](https://h0lzh0lz.github.io/esp32-mvv-abfahrt/demo/?lang=de)** · **[Fahrplankarte](https://h0lzh0lz.github.io/esp32-mvv-abfahrt/karte/?lang=de)** (Bahnen, Trams, Busse und Nachtlinien nach Fahrplan)

> **Stand:** Die Firmware ist am PC geprüft, aber noch nicht am Board getestet.

## Funktionen

- Bis zu acht Haltestellen, Wechsel per Taste oder automatisch
- Vier oder fünf Abfahrten: Linie in ihrer Farbe, Ziel, Gleis, Minuten oder Uhrzeit
- Verspätung in Rot, Ausfall durchgestrichen und beschriftet
- Haltestellen nach Namen oder in deiner Nähe suchen
- Filter nach Verkehrsmittel, Linie und Richtung
- Fußweg je Haltestelle: Unerreichbares wird dunkel oder verschwindet
- Bei einer Störung zählen die letzten Daten weiter, ihr Alter steht oben
- Nachtabschaltung, Deutsch und Englisch

| Dunkelblau | Schwarz |
|---|---|
| ![](docs/readme/blau.png) | ![](docs/readme/schwarz.png) |
| ![](docs/readme/fussweg.png) | ![](docs/readme/schwarz-5.png) |

## Installation

**Schnellstart:** zwei Seiten zum Ausdrucken, [Deutsch](docs/Schnellstart.pdf) und [Englisch](docs/Quick-start.pdf)

- **Im Browser (am einfachsten):** [Projektseite](https://h0lzh0lz.github.io/esp32-mvv-abfahrt/?lang=de#installation) in Chrome oder Edge am PC öffnen, Board anschließen, „Firmware installieren“. Bei einem Update das Löschen nicht ankreuzen, dann bleiben die Einstellungen erhalten.
- **Arduino IDE:** [MvvAbfahrt.zip](https://h0lzh0lz.github.io/esp32-mvv-abfahrt/arduino/MvvAbfahrt.zip) entpacken, `MvvAbfahrt/MvvAbfahrt.ino` öffnen. Im Boardverwalter „esp32 by Espressif“ installieren (geprüft mit 3.3.12), im Bibliotheksverwalter *LovyanGFX* 1.3.1 und *ArduinoJson* 7.4.2. Board *LilyGo T-Display-S3*, *USB CDC On Boot*: *Enabled*, hochladen.
- **PlatformIO:** Repository klonen, dann `pio run -t upload`.

Board nicht erkannt? `BOOT` halten, `RST` drücken, `BOOT` loslassen und neu versuchen.

### Einrichten

1. Mit dem Handy das WLAN **MVV-Abfahrt** wählen und auf der Seite, die sich öffnet (`http://192.168.4.1`), dein Heimnetz speichern.
2. Im Heimnetz `http://mvv-abfahrt.local` öffnen und deine Haltestelle suchen.

## Bedienung

| Taste | kurz | lang |
|---|---|---|
| BOOT | nächste Haltestelle | WLAN-Info, Setup-WLAN öffnen |
| KEY | Filter: alle, S-Bahn, U-Bahn, Tram, Bus, Zug | Display dunkel |

### Einstellungen im Browser

Im Heimnetz unter `http://mvv-abfahrt.local`, im Setup-WLAN unter `http://192.168.4.1`. Im Menü steckt auch die Fahrplankarte (`/karte/`): Sie liegt fertig auf dem Board und läuft ohne Internet, neue Fahrpläne bringt ein Firmware-Update. Ist das Board online, zeigt sie dort die Fahrzeuge mit Echtzeit (Busse im Umland, sobald du einen antippst; erst U- und S-Bahn, dann Regio, Tram und Bus, die übrigen Karten lädt es im Hintergrund): grüner Punkt pünktlich, roter Punkt verspätet, ohne Punkt nach Fahrplan. Die Lage ist aus Fahrplan und Verspätung berechnet, kein GPS. Die Karte im Netz bleibt beim Fahrplan. Ohne Board kannst du alles in der [Demo](https://h0lzh0lz.github.io/esp32-mvv-abfahrt/demo/?lang=de) ausprobieren. Mehrere Boards im selben Netz nummerieren sich selbst: Das erste heißt `mvv-abfahrt-1.local`, das zweite `mvv-abfahrt-2.local`. Auf `mvv-abfahrt.local` hört das erste.

| Einstellung | Bedeutung | Standard |
|---|---|---|
| **Je Haltestelle** |  |  |
| Name auf dem Display | frei wählbar, zum Beispiel kürzer | Name aus der Suche |
| Verkehrsmittel | S-Bahn, U-Bahn, Tram, Bus, Zug, einzeln an oder aus | alle |
| Nur diese Linien | mit Komma getrennt, zum Beispiel `S1, U3`; ein Minus davor blendet eine Linie aus: `-52` | alle |
| Nur diese Richtungen | Zielname oder ein Teil davon, zum Beispiel `Flughafen, Freising` | alle |
| Fußweg zur Haltestelle | 0 bis 30 Minuten | aus |
| **Für alle** |  |  |
| Automatisch wechseln | nächste Haltestelle nach 15 bis 120 Sekunden | aus |
| Zu Fuß nicht mehr erreichbar | abdunkeln oder ausblenden, wirkt nur mit eingetragenem Fußweg | abdunkeln |
| Aussehen | Dunkelblau: eine Zeile je Abfahrt. Schwarz: Linie als Farbfläche, darunter Uhrzeit und Gleis | Dunkelblau |
| Schriftgröße | groß mit 4 oder klein mit 5 Abfahrten | groß |
| Abfahrt anzeigen als | Minuten oder Uhrzeit | Minuten |
| Lange Zielnamen | laufen lassen oder kürzen | laufen lassen |
| Datenquelle | MVV, als Reserve MVG (kennt keine Regionalzüge) | MVV |
| Helligkeit | 5 bis 100 % | 80 % |
| Bild um 180° drehen | für die USB-Buchse auf der anderen Seite | aus |
| Nachtabschaltung | mit Beginn, Ende und Helligkeit (0 bis 50 %). Bei 0 ist das Display aus und die Abfragen ruhen, ein Tastendruck weckt es für eine Minute | aus; 23 bis 5:30 Uhr, Display aus |
| Sprache | Deutsch oder Englisch, wechselt mit der Sprache der Seite | Deutsch |

Änderungen wirken sofort und bleiben gespeichert. „Anzeige auf Standard zurücksetzen“ lässt Haltestellen und WLAN stehen, „Alles löschen“ nicht.

**WLAN:** Bis zu 8 Netze lassen sich speichern, das Board nimmt das stärkste. Der ESP32 kann nur 2,4 GHz. Für das Setup-WLAN kannst du ein Passwort festlegen (8 bis 63 Zeichen). Vergessen? `BOOT` lang drücken, das Display zeigt es an.

**Sicherheit:** Die Seite hat kein eigenes Passwort: Wer im selben WLAN ist, kann die Einstellungen ändern. Gespeicherte WLAN-Passwörter zeigt sie nie an.

## Daten

Die Tafel fragt die Fahrplanauskunft des MVV (EFA) ab, je Haltestelle höchstens alle 30 Sekunden, umschaltbar auf die Schnittstelle der MVG. Beide sind nicht als öffentliche Schnittstelle zugesagt und können sich ändern. Bitte nur privat und nicht kommerziell nutzen. Die angekündigte offizielle TRIAS-Schnittstelle des MVV war im Dezember 2026 noch nicht offen.

## Hardware

Gebraucht wird nur das [LILYGO T-Display-S3](https://github.com/Xinyuan-LilyGO/T-Display-S3) und ein USB-C-Datenkabel, zu verdrahten ist nichts. **Nicht geeignet** sind die Versionen AMOLED, Pro und Long, sie haben andere Displays. Die Touch-Version sollte gehen, der Touchscreen wird aber nicht benutzt.

| | |
|---|---|
| Chip | ESP32-S3R8, 16 MB Flash, 8 MB PSRAM |
| Display | 1,9″-LCD, ST7789, 320 × 170 Pixel, 8-Bit-Parallelbus |
| Daten D0 bis D7 | GPIO 39, 40, 41, 42, 45, 46, 47, 48 |
| WR / RD / DC / CS / RST | GPIO 8 / 9 / 7 / 6 / 5 |
| Hintergrundlicht / Display-Strom | GPIO 38 / 15 |
| Tasten BOOT / KEY | GPIO 0 / 14 |

## Technik

**Daten:** Das Board fragt die Fahrplanauskunft des MVV (EFA) ab, je Haltestelle höchstens alle 30 Sekunden. Nach Fehlern wartet es länger, bei dunklem Display fragt es gar nicht. Es prüft das Zertifikat des Servers. Zwischen den Abfragen rechnet es die Minuten selbst weiter.

**Reserve:** Auf der Einstellungsseite lässt sich auf die Schnittstelle der MVG umschalten. Für beide Schnittstellen gibt es keine Zusage, dass sie bleiben, wie sie sind.

**Aufbau:** Anzeigen, Abfragen und Weboberfläche laufen in getrennten Tasks und halten sich nicht auf. Der Kern (Zeichnen, Auswertung, Bedienung) kennt keine Hardware. Derselbe Code läuft auf dem Board, in den Tests am PC und als WebAssembly auf der Projektseite.

**Datenschutz:** Übertragen wird nur die Kennung der Haltestelle oder dein Suchbegriff, an MVV oder MVG. Die Uhrzeit kommt von Zeitservern der PTB, von pool.ntp.org oder Google. Bei „In meiner Nähe“ bleibt dein Standort im Browser.

## Fehlersuche

| Was du siehst | Was hilft |
|---|---|
| Kein Anschluss im Browser, Installation bricht ab | `BOOT` halten, Board neu einstecken, `BOOT` loslassen, noch einmal versuchen. Anderes USB-Kabel probieren. |
| „Kein WLAN“ | Der ESP32 kann nur 2,4 GHz. `BOOT` lang drücken und im Setup-WLAN Name und Passwort prüfen. |
| `mvv-abfahrt.local` öffnet sich nicht | `BOOT` lang drücken, das Display zeigt die IP-Adresse. Diese im Browser eingeben. |
| „Keine Daten“ | Meist eine Störung beim Server. Das Protokoll auf der Einstellungsseite nennt den Grund. Dauert es länger, die Datenquelle umschalten. |
| „Gerade keine Abfahrten“ | Filter der Haltestelle prüfen, nachts fährt oft wirklich nichts. |
| Die Zeiten weichen vom Aushang ab | Es zählt die Echtzeit. Ohne Echtzeitdaten steht die geplante Zeit da. |

## Selbst bauen

```
pip install platformio ziglang==0.17.1
pio run -t upload            # Firmware bauen und aufspielen
bash tests/run.sh            # Tests am PC, ohne Board
bash tools/build_web.sh      # alles, Ergebnis in site/
```

Nach jedem Push auf `main` baut GitHub Actions Firmware, Demo und Projektseite. Der Kern in `firmware/core/` kennt keine Hardware und läuft unverändert auf dem Board, in den Tests und im Browser.

### Aufbau

| Pfad | Inhalt |
|---|---|
| `firmware/core/` | Kern ohne Hardware: `tafel` und `draw` Anzeige, `parse` Auswertung der Antworten, `zeit` Zeitrechnung, `colors` Linienfarben, `settings.h` Einstellungen |
| `firmware/` | `main` Anzeige und Tasten, `feed` Abfragen, `net` WLAN, `web` Schnittstelle, `store` Speicher, `board.h` Pins |
| `web/` | Einstellungsseite, Projektseite, ESP Web Tools |
| `emu/` | Anzeige als WebAssembly und erfundene Beispieldaten |
| `tests/`, `tools/` | Tests mit gespeicherten Antworten von MVV und MVG, Bau der Seiten, Schriften und Bilder |

### Version

Die erste Stelle zeigt den Stand: `0` noch nicht am Board getestet, `1` getestet, `2` getestet und auf einem fremden Projekt aufgebaut. Die mittlere zählt größere Änderungen, die letzte kleinere. Diese zählt von selbst: Jeder Commit mit einer Änderung an Code oder Webseite erhöht sie um eins, reine Text- und Doku-Änderungen nicht. Für eine größere Änderung setzt man die Grundversion `FIRMWARE_VERSION` in `firmware/config.h` von Hand, zum Beispiel auf `1.3.0`. `python3 tools/version.py` zeigt die aktuelle Nummer. Auf dem Gerät steht sie unter „Status“ auf der Einstellungsseite und in der WLAN-Info auf dem Display (`BOOT` lang).

## Herkunft und Lizenzen

MIT, © 2026 Christian Holz ([LICENSE](LICENSE)). Darin enthalten oder verwendet:

| Was | Woher | Lizenz |
|---|---|---|
| WLAN, Tasten, Aufbau der Seiten | [esp32-DigitalRain-Matrix](https://github.com/H0LZH0LZ/esp32-DigitalRain-Matrix), [esp32-mini-cpu](https://github.com/H0LZH0LZ/esp32-mini-cpu) | MIT |
| Display | [LovyanGFX](https://github.com/lovyan03/LovyanGFX) | FreeBSD, MIT |
| JSON | [ArduinoJson](https://arduinojson.org) | MIT |
| Arduino | [arduino-esp32](https://github.com/espressif/arduino-esp32) | LGPL 2.1 |
| Installation im Browser | [ESP Web Tools](https://github.com/esphome/esp-web-tools) | Apache 2.0 |
| Schrift Display | Fira Sans Condensed | SIL OFL 1.1 |
| Schrift Webseiten | Raleway | SIL OFL 1.1 |
| Fahrplandaten | MVV GmbH, MVG mbH | Rechte bei den Anbietern |
| Haltestellen und Linien für Demo, Fahrplankarte und „In meiner Nähe“ | Münchner Verkehrs- und Tarifverbund GmbH (MVV), GTFS-Version 20261222, abgerufen am 26.12.2026, bearbeitet | CC BY |
| Linienfarben | Netzpläne des MVV, Tram 29: [Traewelling/line-colors](https://github.com/Traewelling/line-colors) | |

Anregung: [ttgo-departure-board](https://github.com/johannesmutter95/ttgo-departure-board) (GPL-3.0), ohne übernommenen Code.
