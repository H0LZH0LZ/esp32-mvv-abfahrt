#!/usr/bin/env bash
# Baut alles neu: Tests, Tafel als WebAssembly, Einstellungsseite, Demo, Projektseite und Firmware.
#
#   pip install platformio ziglang==0.17.1
#   bash tools/build_web.sh [ausgabeordner]      Standard: site
#
# PIO / ZIG: eigene Aufrufe, z. B. ZIG="zig". Läuft genauso in GitHub Actions.
set -euo pipefail
cd "$(dirname "$0")/.."
export PIO="${PIO:-pio}"
OUT="${1:-site}"

bash tests/run.sh
rm -rf "$OUT"; mkdir -p "$OUT/firmware" "$OUT/img"
tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
bash emu/build.sh "$tmp/tafel.wasm"
python3 tools/gen_pages.py "$tmp/tafel.wasm" "$OUT"

# Firmware: vier Teile statt eines Gesamtimages, so bleiben gespeicherte Einstellungen erhalten
"$PIO" run -e t-display-s3
build=.pio/build/t-display-s3
core="$("$PIO" system info --json-output | python3 -c 'import json,sys; print(json.load(sys.stdin)["core_dir"]["value"])')"
cp "$build/bootloader.bin" "$build/partitions.bin" "$build/firmware.bin" \
   "$core/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin" "$OUT/firmware/"
version="$(sed -n 's/.*FIRMWARE_VERSION "\(.*\)".*/\1/p' firmware/config.h)"
sed "s/__VERSION__/$version/" web/manifest.json > "$OUT/manifest.json"
cp web/projekt.html "$OUT/index.html"
cp -r web/ewt "$OUT/"
cp docs/img/* "$OUT/img/"
echo "Fertig: $OUT (Version $version)"
