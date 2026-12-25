// Abfahrten und Haltestellen, unabhängig von Datenquelle und Hardware.
#pragma once
#include <stdint.h>

enum Mode : uint8_t { M_SBAHN, M_UBAHN, M_TRAM, M_BUS, M_TRAIN, MODE_COUNT };
constexpr uint8_t ALL_MODES = (1 << MODE_COUNT) - 1;

struct Departure {
  char     line[12];
  char     dest[64];
  char     platform[6];     // leer = unbekannt
  uint8_t  mode;
  bool     cancelled;
  bool     realtime;        // expected stammt aus Echtzeitdaten
  uint32_t planned;         // UTC, Sekunden seit 1970
  uint32_t expected;        // ohne Echtzeit gleich planned
};

struct Stop {
  char    id[32];           // feste Kennung, z. B. de:09162:2 (nie nach dem Namen abfragen)
  char    name[48];
  uint8_t modes;            // Verkehrsmittel, ein Bit je Mode
  char    lines[64];        // "S1, U3" = nur diese, "-S8" = ohne diese; leer = alle
  char    dirs[96];         // Teile von Zielnamen, mit Komma getrennt; leer = alle
  uint8_t walk;             // Fußweg in Minuten
};

constexpr int MAX_STOPS = 8;
constexpr int MAX_DEPS  = 40;

struct FoundStop { char id[32]; char name[48]; char place[32]; };
constexpr int MAX_FOUND_STOPS = 12;
