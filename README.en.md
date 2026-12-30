# MVV Departure Board

🇩🇪 [Deutsch](README.md) · 🇬🇧 **English**

Departure board for Munich public transport (MVV) on the **LILYGO T-Display-S3**: S-Bahn, U-Bahn, tram, bus and regional trains at your stop, with live delays and cancellations.

Private project, **not an official service** of MVV or MVG. All pictures show made-up sample data.

![Departure board with sample data](docs/readme/tafel.gif)

**[Project page with browser installation](https://h0lzh0lz.github.io/esp32-mvv-abfahrt/?lang=en)** · **[Demo](https://h0lzh0lz.github.io/esp32-mvv-abfahrt/demo/?lang=en)** · **[Timetable map](https://h0lzh0lz.github.io/esp32-mvv-abfahrt/karte/?lang=en)** (trains, trams, buses and night lines by timetable)

> **Status:** the firmware has been checked on a PC but not yet tested on the board.

## Features

- Up to eight stops, switched by button or automatically
- Four or five departures: line in its colour, destination, platform, minutes or time
- Delays in red, cancelled trips crossed out and labelled
- Search for stops by name or near you
- Filters for mode, line and direction
- Walking time per stop: out-of-reach departures are dimmed or hidden
- If something fails, the last data keeps counting down and its age is shown at the top
- Night switch-off, German and English

| Dark blue | Black |
|---|---|
| ![](docs/readme/blau.png) | ![](docs/readme/schwarz.png) |
| ![](docs/readme/fussweg.png) | ![](docs/readme/schwarz-5.png) |

## Installation

**Quick start:** two pages for printing, [English](docs/Quick-start.pdf) and [German](docs/Schnellstart.pdf)

- **In the browser (easiest):** open the [project page](https://h0lzh0lz.github.io/esp32-mvv-abfahrt/?lang=en#installation) in Chrome or Edge on a PC, connect the board, “Install firmware”. When updating, leave the erase box unticked to keep your settings.
- **Arduino IDE:** unpack [MvvAbfahrt.zip](https://h0lzh0lz.github.io/esp32-mvv-abfahrt/arduino/MvvAbfahrt.zip), open `MvvAbfahrt/MvvAbfahrt.ino`. Install “esp32 by Espressif” in the Boards Manager (checked with 3.3.12) and *LovyanGFX* 1.3.1 and *ArduinoJson* 7.4.2 in the Library Manager. Board *LilyGo T-Display-S3*, *USB CDC On Boot*: *Enabled*, upload.
- **PlatformIO:** clone the repository, then `pio run -t upload`.

Board not detected? Hold `BOOT`, press `RST`, release `BOOT` and try again.

### Set up

1. On your phone, join the Wi-Fi **MVV-Abfahrt** and save your home network on the page that opens (`http://192.168.4.1`).
2. In your home network, open `http://mvv-abfahrt.local` and search for your stop.

## Operation

| Button | short | long |
|---|---|---|
| BOOT | next stop | Wi-Fi info, open the setup Wi-Fi |
| KEY | filter: all, S-Bahn, U-Bahn, tram, bus, train | display dark |

### Settings in the browser

In your home network at `http://mvv-abfahrt.local`, in the setup Wi-Fi at `http://192.168.4.1`. The menu also holds the timetable map (`/karte/`): it is stored on the board and works without internet, a firmware update brings new timetables. When the board is online, it shows vehicles with live data there (buses outside Munich once you tap one; U-Bahn and S-Bahn first, then regional trains, trams and buses, the other maps load in the background): green dot on time, red dot late, no dot by timetable. Positions are calculated from timetable and delay, not GPS. The online map stays with the timetable. Without a board you can try everything in the [demo](https://h0lzh0lz.github.io/esp32-mvv-abfahrt/demo/?lang=en). Several boards on the same network number themselves: the first is called `mvv-abfahrt-1.local`, the second `mvv-abfahrt-2.local`. The first one also answers to `mvv-abfahrt.local`.

| Setting | Meaning | Default |
|---|---|---|
| **Per stop** |  |  |
| Name on the display | free text, for example a shorter one | name from the search |
| Modes | S-Bahn, U-Bahn, tram, bus, train, each on or off | all |
| Only these lines | separated by commas, for example `S1, U3`; a leading minus hides a line: `-52` | all |
| Only these directions | destination or part of it, for example `Flughafen, Freising` | all |
| Walking time to the stop | 0 to 30 minutes | off |
| **For all stops** |  |  |
| Switch automatically | next stop after 15 to 120 seconds | off |
| Out of reach on foot | dim or hide, only applies with a walking time set | dim |
| Look | dark blue: one line per departure. Black: line number as a colour block, time and platform below | dark blue |
| Font size | large with 4 or small with 5 departures | large |
| Show departures as | minutes or time | minutes |
| Long destinations | scroll or shorten | scroll |
| Data source | MVV, with MVG as a fallback (has no regional trains) | MVV |
| Brightness | 5 to 100 % | 80 % |
| Turn the picture by 180° | for the USB socket on the other side | off |
| Switch off at night | with start, end and brightness (0 to 50 %). At 0 the display is off and requests pause, any button wakes it for a minute | off; 23:00 to 5:30, display off |
| Language | German or English, follows the language of the page | German |

Changes take effect at once and stay saved. “Reset the display settings to defaults” keeps stops and Wi-Fi, “Erase everything” does not.

**Wi-Fi:** up to 8 networks can be saved, the board picks the strongest. The ESP32 only supports 2.4 GHz. You can set a password for the setup Wi-Fi (8 to 63 characters). Forgotten? Long-press `BOOT`, the display shows it.

**Security:** the page has no password of its own: anyone on the same Wi-Fi can change the settings. It never shows saved Wi-Fi passwords.

## Data

The board queries the MVV journey planner (EFA), at most every 30 seconds per stop, and can be switched to the MVG interface. Neither is promised as a public interface, so both may change. Please use it privately and non-commercially only. The official TRIAS interface announced by MVV was not open yet in December 2026.

## Hardware

You only need the [LILYGO T-Display-S3](https://github.com/Xinyuan-LilyGO/T-Display-S3) and a USB-C data cable, no wiring. The AMOLED, Pro and Long versions are **not suitable**, they have different displays. The touch version should work, but the touch screen is not used.

| | |
|---|---|
| Chip | ESP32-S3R8, 16 MB flash, 8 MB PSRAM |
| Display | 1.9″ LCD, ST7789, 320 × 170 pixels, 8-bit parallel bus |
| Data D0 to D7 | GPIO 39, 40, 41, 42, 45, 46, 47, 48 |
| WR / RD / DC / CS / RST | GPIO 8 / 9 / 7 / 6 / 5 |
| Backlight / display power | GPIO 38 / 15 |
| Buttons BOOT / KEY | GPIO 0 / 14 |

## How it works

**Data:** the board queries the MVV journey planner (EFA), at most every 30 seconds per stop. After errors it waits longer, and with a dark display it does not ask at all. It verifies the server certificate. Between requests it keeps counting the minutes itself.

**Fallback:** the settings page can switch to the MVG interface. Neither interface comes with a promise that it will stay as it is.

**Structure:** display, requests and web interface run in separate tasks and do not hold each other up. The core (drawing, evaluation, operation) knows no hardware. The same code runs on the board, in the PC tests and as WebAssembly on the project page.

**Privacy:** only the stop ID or your search term is sent, to MVV or MVG. The time comes from the time servers of PTB, pool.ntp.org or Google. With “Near me”, your location stays in the browser.

## Troubleshooting

| What you see | What helps |
|---|---|
| No port in the browser, installation fails | Hold `BOOT`, plug the board in again, release `BOOT` and try once more. Try another USB cable. |
| “No Wi-Fi” | The ESP32 only supports 2.4 GHz. Long-press `BOOT` and check name and password in the setup Wi-Fi. |
| `mvv-abfahrt.local` does not open | Long-press `BOOT`, the display shows the IP address. Enter it in the browser. |
| “No data” | Usually a problem on the server. The log on the settings page gives the reason. If it lasts, switch the data source. |
| “No departures right now” | Check the filters of the stop; at night there is often really nothing running. |
| Times differ from the printed timetable | Real-time data counts. Without it, the planned time is shown. |

## Building it yourself

```
pip install platformio ziglang==0.17.1
pio run -t upload            # build and flash the firmware
bash tests/run.sh            # tests on the PC, no board needed
bash tools/build_web.sh      # everything, result in site/
```

GitHub Actions builds firmware, demo and project page on every push to `main`. The core in `firmware/core/` knows no hardware and runs unchanged on the board, in the tests and in the browser.

### Structure

| Path | Content |
|---|---|
| `firmware/core/` | core without hardware: `tafel` and `draw` display, `parse` evaluating the answers, `zeit` time, `colors` line colours, `settings.h` settings |
| `firmware/` | `main` display and buttons, `feed` requests, `net` Wi-Fi, `web` interface, `store` storage, `board.h` pins |
| `web/` | settings page, project page, ESP Web Tools |
| `emu/` | display as WebAssembly and made-up sample data |
| `tests/`, `tools/` | tests with saved answers from MVV and MVG, building pages, fonts and pictures |

### Version

The first digit shows the status: `0` not yet tested on the board, `1` tested, `2` tested and based on someone else’s project. The middle one counts larger changes, the last one smaller ones. It counts by itself: every commit that changes code or web pages raises it by one, pure text and documentation changes do not. For a larger change, set the base version `FIRMWARE_VERSION` in `firmware/config.h` by hand, for example to `1.3.0`. `python3 tools/version.py` shows the current number. On the device it is listed under “Status” on the settings page and in the Wi-Fi info on the display (hold `BOOT`).

## Origin and licenses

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
| Stops and lines for the demo, timetable map and “Near me” | Münchner Verkehrs- und Tarifverbund GmbH (MVV), GTFS version 20261222, retrieved on 26 December 2026, modified | CC BY |
| Line colours | MVV network maps, tram 29: [Traewelling/line-colors](https://github.com/Traewelling/line-colors) | |

Inspiration: [ttgo-departure-board](https://github.com/johannesmutter95/ttgo-departure-board) (GPL-3.0), no code taken from it.
