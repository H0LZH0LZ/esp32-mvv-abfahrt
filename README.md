# ESP32 MVV-Abfahrtstafel

🇩🇪 **Deutsch** · 🇬🇧 [English](README.en.md)

Abfahrtstafel für den Münchner Verkehrsverbund (MVV) auf dem **LILYGO T-Display-S3**: S-Bahn, U-Bahn, Tram, Bus und Regionalzug deiner Haltestelle, mit Verspätungen und Ausfällen in Echtzeit.

![Abfahrtstafel mit Beispieldaten](docs/img/tafel.gif)

Privates Projekt, **kein offizielles Angebot** von MVV oder MVG. Alle Bilder zeigen erfundene Beispieldaten.

> **Stand:** Version 1.0.0 ist am PC geprüft, aber noch nicht auf dem Board bestätigt.

**[Projektseite mit Installation im Browser](https://h0lzh0lz.github.io/esp32-mvv-abfahrt/)** · **[Demo](https://h0lzh0lz.github.io/esp32-mvv-abfahrt/demo/)**

| Dunkelblau | Schwarz |
|---|---|
| ![](docs/img/blau.png) | ![](docs/img/schwarz.png) |
| ![](docs/img/fussweg.png) | ![](docs/img/schwarz-5.png) |

## Was sie kann

- Bis zu acht Haltestellen, Wechsel per Taste oder automatisch
- Vier oder fünf Abfahrten: Linie in ihrer Farbe, Ziel, Gleis, Minuten oder Uhrzeit
- Verspätung in Rot, Ausfall durchgestrichen und beschriftet
- Filter nach Verkehrsmittel, Linie und Richtung
- Fußweg je Haltestelle: Unerreichbares wird dunkel oder verschwindet
- Bei einer Störung zählen die letzten Daten weiter, ihr Alter steht oben
- Nachtabschaltung, Deutsch und Englisch

## Installieren und einrichten

1. [Projektseite](https://h0lzh0lz.github.io/esp32-mvv-abfahrt/#installation) in Chrome oder Edge am PC öffnen, Board anschließen, „Firmware installieren“.
2. Mit dem Handy das WLAN **MVV-Abfahrt** wählen und auf der Seite, die sich öffnet (`http://192.168.4.1`), dein Heimnetz speichern.
3. Im Heimnetz `http://mvv-abfahrt.local` öffnen und deine Haltestelle suchen.

Bei einem Update das Löschen **nicht** ankreuzen, dann bleiben die Einstellungen erhalten.

## Tasten

| Taste | kurz | lang |
|---|---|---|
| BOOT | nächste Haltestelle | WLAN-Info, Setup-WLAN öffnen |
| KEY | Filter: alle, S-Bahn, U-Bahn, Tram, Bus, Zug | Display dunkel |

## Selbst bauen

```
pip install platformio ziglang==0.17.1
pio run -t upload            # Firmware bauen und aufspielen
bash tests/run.sh            # Tests am PC, ohne Board
bash tools/build_web.sh      # alles, Ergebnis in site/
```

Nach jedem Push auf `main` baut GitHub Actions Firmware, Demo und Projektseite. Der Kern in `firmware/core/` kennt keine Hardware und läuft unverändert auf dem Board, in den Tests und im Browser.

## Daten

Die Tafel fragt die Fahrplanauskunft des MVV (EFA) ab, je Haltestelle höchstens alle 30 Sekunden, umschaltbar auf die Schnittstelle der MVG. Beide sind nicht als öffentliche Schnittstelle zugesagt und können sich ändern. Bitte nur privat und nicht kommerziell nutzen. Die angekündigte offizielle TRIAS-Schnittstelle des MVV war im Dezember 2026 noch nicht offen.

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
| Haltestellen und Linien der Demo | Münchner Verkehrs- und Tarifverbund GmbH (MVV), GTFS-Version 20261222, abgerufen am 26.12.2026, bearbeitet | CC BY |
| Linienfarben | Netzpläne des MVV, Tram 29: [Traewelling/line-colors](https://github.com/Traewelling/line-colors) | |

Anregung: [ttgo-departure-board](https://github.com/johannesmutter95/ttgo-departure-board) (GPL-3.0), ohne übernommenen Code.
