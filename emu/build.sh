#!/usr/bin/env bash
# Baut die Tafel als WebAssembly: emu/build.sh <ausgabe.wasm>   (braucht Zig: pip install ziglang)
set -euo pipefail
cd "$(dirname "$0")/.."
json=.pio/libdeps/t-display-s3/ArduinoJson
[ -d "$json" ] || "${PIO:-pio}" pkg install -e t-display-s3 -l bblanchon/ArduinoJson@7.4.2 --no-save
${ZIG:-python3 -m ziglang} c++ -target wasm32-wasi -Oz -DBUILD_VERSION="$(python3 tools/version.py)" -std=c++17 -fno-exceptions -fno-rtti -mexec-model=reactor \
  -Wall -isystem "$json/src" -Wl,--strip-all -Wl,--gc-sections -ffunction-sections -fdata-sections \
  -o "$1" emu/emu.cpp emu/demo.cpp firmware/core/*.cpp
