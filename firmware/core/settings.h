// Einstellungen, die sich auf der Webseite des Geräts ändern lassen. Diese Tabelle gilt für
// Firmware, Einstellungsseite, Tests und Demo; Grenzen und Standardwerte stehen nur hier.
#pragma once
#include <stdint.h>

enum Param : uint8_t {
  P_STYLE, P_ROWS, P_CLOCK, P_LONG, P_UNREACH, P_CYCLE, P_BACKLIGHT, P_FLIP,
  P_NIGHT, P_NIGHT_FROM, P_NIGHT_TO, P_NIGHT_LIGHT, P_SOURCE, P_LANG, PARAM_COUNT
};

struct ParamInfo { const char* key; int16_t min, max, def; };   // key: höchstens 15 Zeichen (NVS)

static const ParamInfo PARAMS[PARAM_COUNT] = {
  {"style",      0,    1,    0},   // Aussehen: 0 Dunkelblau (eine Zeile), 1 Schwarz (Farbband, zweite Zeile mit Uhrzeit und Gleis)
  {"rows",       4,    5,    4},   // Abfahrten auf dem Display: 4 = große Schrift, 5 = kleine
  {"clock",      0,    1,    0},   // 0 Minuten bis zur Abfahrt, 1 Uhrzeit
  {"long",       0,    1,    1},   // lange Ziele: 0 kürzen, 1 laufen lassen
  {"unreach",    0,    1,    0},   // zu Fuß nicht mehr erreichbar: 0 abdunkeln, 1 ausblenden
  {"cycle",      0,  120,    0},   // automatischer Wechsel der Haltestelle, s; 0 = aus, sonst mindestens 15
  {"backlight",  5,  100,   80},   // Helligkeit, %
  {"flip",       0,    1,    0},   // Display um 180 Grad drehen
  {"night",      0,    1,    0},   // Nachtabschaltung
  {"nightfrom",  0, 1439, 1380},   // ... von, Minuten seit Mitternacht
  {"nightto",    0, 1439,  330},   // ... bis
  {"nightlight", 0,   50,    0},   // ... Helligkeit in der Nacht, %; 0 = Display aus, keine Abfragen
  {"source",     0,    1,    0},   // Datenquelle: 0 MVV (EFA), 1 MVG
  {"lang",       0,    1,    0},   // Sprache: 0 Deutsch, 1 Englisch
};

struct Settings {
  int16_t v[PARAM_COUNT];
  Settings() { reset(); }
  void reset() { for (int i = 0; i < PARAM_COUNT; i++) v[i] = PARAMS[i].def; }
  void set(int i, long x) {
    x = x < PARAMS[i].min ? PARAMS[i].min : x > PARAMS[i].max ? PARAMS[i].max : x;
    if (i == P_CYCLE && x > 0 && x < 15) x = 15;
    v[i] = int16_t(x);
  }
  int operator[](int i) const { return v[i]; }
};
