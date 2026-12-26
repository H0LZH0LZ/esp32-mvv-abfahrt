# ESP32 MVV Departure Board

🇩🇪 [Deutsch](README.md) · 🇬🇧 **English**

Departure board for Munich public transport (MVV) on the **LILYGO T-Display-S3**: S-Bahn, U-Bahn, tram, bus and regional trains at your stop, with live delays and cancellations.

![Departure board with sample data](docs/img/tafel.gif)

Private project, **not an official service** of MVV or MVG. All pictures show made-up sample data.

> **Status:** version 1.0.0 has been checked on a PC but not yet confirmed on the board.

**[Project page with browser installation](https://h0lzh0lz.github.io/esp32-mvv-abfahrt/?lang=en)** · **[Demo](https://h0lzh0lz.github.io/esp32-mvv-abfahrt/demo/?lang=en)**

| Dark blue | Black |
|---|---|
| ![](docs/img/blau.png) | ![](docs/img/schwarz.png) |
| ![](docs/img/fussweg.png) | ![](docs/img/schwarz-5.png) |

## Features

- Up to eight stops, switched by button or automatically
- Four or five departures: line in its colour, destination, platform, minutes or time
- Delays in red, cancelled trips crossed out and labelled
- Filters for mode, line and direction
- Walking time per stop: out-of-reach departures are dimmed or hidden
- If something fails, the last data keeps counting down and its age is shown at the top
- Night switch-off, German and English

## Installing and setting up

1. Open the [project page](https://h0lzh0lz.github.io/esp32-mvv-abfahrt/?lang=en#installation) in Chrome or Edge on a PC, connect the board, “Install firmware”.
2. On your phone, join the Wi-Fi **MVV-Abfahrt** and save your home network on the page that opens (`http://192.168.4.1`).
3. In your home network, open `http://mvv-abfahrt.local` and search for your stop.

When updating, leave the erase box **unticked** to keep your settings.

## Buttons

| Button | short | long |
|---|---|---|
| BOOT | next stop | Wi-Fi info, open the setup Wi-Fi |
| KEY | filter: all, S-Bahn, U-Bahn, tram, bus, train | display dark |

## Building it yourself

```
pip install platformio ziglang==0.17.1
pio run -t upload            # build and flash the firmware
bash tests/run.sh            # tests on the PC, no board needed
bash tools/build_web.sh      # everything, result in site/
```

GitHub Actions builds firmware, demo and project page on every push to `main`. The core in `firmware/core/` knows no hardware and runs unchanged on the board, in the tests and in the browser.

## Data

The board queries the MVV journey planner (EFA), at most every 30 seconds per stop, and can be switched to the MVG interface. Neither is promised as a public interface, so both may change. Please use it privately and non-commercially only. The official TRIAS interface announced by MVV was not open yet in December 2026.

## Origin and licences

MIT, © 2026 Christian Holz ([LICENSE](LICENSE)). Contains or uses:

| What | Source | Licence |
|---|---|---|
| Wi-Fi, buttons, page layout | [esp32-DigitalRain-Matrix](https://github.com/H0LZH0LZ/esp32-DigitalRain-Matrix), [esp32-mini-cpu](https://github.com/H0LZH0LZ/esp32-mini-cpu) | MIT |
| Display | [LovyanGFX](https://github.com/lovyan03/LovyanGFX) | FreeBSD, MIT |
| JSON | [ArduinoJson](https://arduinojson.org) | MIT |
| Arduino | [arduino-esp32](https://github.com/espressif/arduino-esp32) | LGPL 2.1 |
| Browser installation | [ESP Web Tools](https://github.com/esphome/esp-web-tools) | Apache 2.0 |
| Display font | Fira Sans Condensed | SIL OFL 1.1 |
| Web page font | Raleway | SIL OFL 1.1 |
| Timetable data | MVV GmbH, MVG mbH | rights with the providers |
| Stops and lines of the demo | Münchner Verkehrs- und Tarifverbund GmbH (MVV), GTFS version 20261222, retrieved on 26 December 2026, modified | CC BY |
| Line colours | MVV network maps, tram 29: [Traewelling/line-colors](https://github.com/Traewelling/line-colors) | |

Inspiration: [ttgo-departure-board](https://github.com/johannesmutter95/ttgo-departure-board) (GPL-3.0), no code taken from it.
