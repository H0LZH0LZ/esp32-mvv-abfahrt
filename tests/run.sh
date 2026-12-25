#!/usr/bin/env bash
# Prüft Auswertung, Zeitrechnung und Anzeige am PC (braucht g++ oder clang++ und PlatformIO für ArduinoJson).
set -euo pipefail
cd "$(dirname "$0")/.."
json=.pio/libdeps/t-display-s3/ArduinoJson
[ -d "$json" ] || "${PIO:-pio}" pkg install -e t-display-s3 -l bblanchon/ArduinoJson@7.4.2 --no-save
out="$(mktemp -d)"; trap 'rm -rf "$out"' EXIT
"${CXX:-g++}" -std=c++17 -O1 -g -Wall -Wextra -Wno-maybe-uninitialized -fsanitize=address,undefined -fno-sanitize-recover \
  -isystem "$json/src" -o "$out/test" tests/test_core.cpp emu/demo.cpp firmware/core/*.cpp
"$out/test"
