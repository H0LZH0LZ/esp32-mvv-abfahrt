#include "demo.h"
#include <string.h>
#include "../firmware/core/parse.h"

struct Service { const char *stop, *line, *dest, *platform; uint8_t mode; uint16_t every, offset; };   // Minuten
static const Service SERVICES[] = {
  {"de:09162:2", "S1", "Freising / Flughafen München", "2", M_SBAHN, 20, 3},
  {"de:09162:2", "S8", "Flughafen München", "1", M_SBAHN, 20, 9},
  {"de:09162:2", "S3", "Holzkirchen", "1", M_SBAHN, 20, 14},
  {"de:09162:2", "S6", "Tutzing", "2", M_SBAHN, 20, 17},
  {"de:09162:2", "U3", "Fürstenried West", "2", M_UBAHN, 10, 4},
  {"de:09162:2", "U3", "Moosach", "1", M_UBAHN, 10, 8},
  {"de:09162:2", "U6", "Garching, Forschungszentrum", "1", M_UBAHN, 10, 1},
  {"de:09162:2", "U6", "Klinikum Großhadern", "2", M_UBAHN, 10, 6},
  {"de:09162:2", "52", "Tierpark Hellabrunn", "", M_BUS, 20, 11},
  {"de:09162:1", "U1", "Olympia-Einkaufszentrum", "1", M_UBAHN, 10, 2},
  {"de:09162:1", "U2", "Messestadt Ost", "2", M_UBAHN, 10, 5},
  {"de:09162:1", "U7", "Neuperlach Zentrum", "2", M_UBAHN, 20, 9},
  {"de:09162:1", "U8", "Olympiazentrum", "1", M_UBAHN, 20, 13},
  {"de:09162:1", "17", "Amalienburgstraße", "1", M_TRAM, 10, 4},
  {"de:09162:1", "18", "Gondrellplatz", "1", M_TRAM, 10, 7},
  {"de:09162:1", "27", "Petuelring", "3", M_TRAM, 10, 0},
  {"de:09162:1", "28", "Scheidplatz", "3", M_TRAM, 20, 16},
  {"de:09162:1", "16", "Romanplatz", "1", M_TRAM, 20, 12},
  {"de:09162:1", "62", "Rotkreuzplatz", "5", M_BUS, 10, 8},
  {"de:09178:2680", "S1", "Leuchtenbergring", "3", M_SBAHN, 20, 6},
  {"de:09178:2680", "RE2", "Regensburg Hbf", "4", M_TRAIN, 60, 28},
  {"de:09178:2680", "RE25", "München Hbf", "2", M_TRAIN, 60, 12},
  {"de:09178:2680", "RB33", "Landshut (Bayern) Hbf", "4", M_TRAIN, 60, 41},
  {"de:09178:2680", "635", "Flughafen, Terminalstraße Mitte", "6", M_BUS, 20, 2},
  {"de:09178:2680", "650", "Kleine Wies ü. Seniorenzentrum", "5", M_BUS, 30, 15},
  // jede andere Haltestelle
  {"", "U5", "Laimer Platz", "1", M_UBAHN, 10, 3},
  {"", "U5", "Neuperlach Süd", "2", M_UBAHN, 10, 7},
  {"", "19", "Pasing Bahnhof", "2", M_TRAM, 10, 5},
  {"", "21", "Westfriedhof", "1", M_TRAM, 10, 9},
  {"", "100", "Hauptbahnhof Nord", "", M_BUS, 10, 1},
  {"", "X30", "Harras", "", M_BUS, 20, 12},
};

struct Extra { char stop[32], line[12], dest[64], platform[6]; uint8_t mode; uint16_t every, offset; };
static Extra extra[MAX_STOPS * 30];
static int   extraN = 0;

void demoClear(const char* id) {
  int n = 0;
  for (int i = 0; i < extraN; i++) if (strcmp(extra[i].stop, id)) extra[n++] = extra[i];
  extraN = n;
}

void demoAdd(const char* id, const char* line, const char* dest, const char* platform, uint8_t mode, uint16_t every, uint16_t offset) {
  if (extraN >= int(sizeof(extra) / sizeof(extra[0])) || !every || mode >= MODE_COUNT) return;
  Extra& e = extra[extraN++];
  copyText(e.stop, sizeof(e.stop), id);
  copyText(e.line, sizeof(e.line), line);
  copyText(e.dest, sizeof(e.dest), dest);
  copyText(e.platform, sizeof(e.platform), platform);
  e.mode = mode; e.every = every; e.offset = offset;
}

int demoDepartures(const char* id, uint32_t now, Departure* out, int max) {
  int n = 0;
  auto add = [&](const char* line, const char* dest, const char* platform, uint8_t mode, uint32_t every, uint32_t offset) {
    const uint32_t step = every * 60;
    for (uint32_t t = (now - 900) / step * step + offset * 60; t < now + 5400; t += step) {
      uint32_t h = (t / 60) * 2654435761u;                  // fester „Zufall“ je Fahrt
      for (const char* p = dest; *p; p++) h = (h ^ uint8_t(*p)) * 16777619u;
      h ^= h >> 15;
      Departure d = {};
      copyText(d.line, sizeof(d.line), line);
      copyText(d.dest, sizeof(d.dest), dest);
      copyText(d.platform, sizeof(d.platform), platform);
      d.mode      = mode;
      d.planned   = t;
      d.cancelled = h % 17 == 0;
      d.realtime  = !d.cancelled;
      d.expected  = d.cancelled ? t : t + (h % 4 == 1 ? 60 + (h >> 8) % 6 * 60 : (h >> 8) % 40);
      if (d.expected + 30 < now) continue;
      int i = n < max ? n++ : max;
      if (i == max) { if (out[max - 1].expected <= d.expected) continue; i = max - 1; }
      for (; i > 0 && out[i - 1].expected > d.expected; i--) out[i] = out[i - 1];
      out[i] = d;
    }
  };
  bool known = false;
  for (int i = 0; i < extraN; i++) if (!strcmp(extra[i].stop, id)) {
    const Extra& e = extra[i];
    known = true;
    add(e.line, e.dest, e.platform, e.mode, e.every, e.offset);
  }
  if (known) return n;
  for (const Service& s : SERVICES) known |= *s.stop && !strcmp(s.stop, id);
  for (const Service& s : SERVICES) if (!strcmp(s.stop, known ? id : "")) add(s.line, s.dest, s.platform, s.mode, s.every, s.offset);
  return n;
}
