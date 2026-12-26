// Browser-Emulation: bindet den unveränderten Kern der Firmware (firmware/core/) an JavaScript an und
// füttert ihn mit den Beispieldaten aus demo.cpp. Gebaut von tools/build_web.sh, benutzt von web/sim.js.
#include <string.h>
#include "../firmware/core/parse.h"
#include "../firmware/core/rle.h"
#include "../firmware/core/tafel.h"
#include "demo.h"

#define EXPORT(name) extern "C" __attribute__((export_name(#name)))

static Tafel     tafel;
static uint16_t  frame[LCD_W * LCD_H];
static uint8_t   rle[RLE_MAX];
static char      text[1024];                 // Texte von JavaScript, durch Nullen getrennt
static Stop      list[MAX_STOPS];
static int       listN = 0;
static Departure deps[MAX_DEPS];

EXPORT(params)    int params_() { return PARAM_COUNT; }
EXPORT(key)       const char* key_(int i) { return PARAMS[i].key; }
EXPORT(limit)     int limit_(int i, int what) { return what == 0 ? PARAMS[i].min : what == 1 ? PARAMS[i].max : PARAMS[i].def; }
EXPORT(get)       int get_(int i) { return tafel.cfg[i]; }
EXPORT(set)       void set_(int i, int v) { tafel.cfg.set(i, v); }
EXPORT(text)      char* text_() { return text; }
EXPORT(netinfo)   void net_(int online, int ap) {
  tafel.net.online = online; tafel.net.ap = ap;
  copyText(tafel.net.ssid, sizeof(tafel.net.ssid), text);
  copyText(tafel.net.host, sizeof(tafel.net.host), "mvv-abfahrt-1");
  copyText(tafel.net.ip, sizeof(tafel.net.ip), "192.168.178.42");
}
EXPORT(stopsNew)  void stopsNew_() { listN = 0; }
EXPORT(stopAdd)   void stopAdd_(int modes, int walk) {
  if (listN >= MAX_STOPS) return;
  Stop& s = list[listN++];
  s = {};
  const char* p = text;
  copyText(s.id, sizeof(s.id), p);       p += strlen(p) + 1;
  copyText(s.name, sizeof(s.name), p);   p += strlen(p) + 1;
  copyText(s.lines, sizeof(s.lines), p); p += strlen(p) + 1;
  copyText(s.dirs, sizeof(s.dirs), p);
  s.modes = uint8_t(modes); s.walk = uint8_t(walk);
}
// Linien einer Haltestelle für die Beispielabfahrten; text: Kennung, Linie, Ziel, Gleis
EXPORT(demoNew)   void demoNew_() { demoClear(text); }
EXPORT(demoLine)  void demoLine_(int mode, int every, int offset) {
  const char* id = text;
  const char* line = id + strlen(id) + 1;
  const char* dest = line + strlen(line) + 1;
  demoAdd(id, line, dest, dest + strlen(dest) + 1, uint8_t(mode), uint16_t(every), uint16_t(offset));
}
EXPORT(stopsSet)  void stopsSet_() { tafel.setStops(list, listN); }
EXPORT(current)   int current_() { return tafel.current(); }
EXPORT(count)     int count_() { return tafel.stopCount() ? tafel.count(tafel.current()) : 0; }
EXPORT(live)      int live_() { return tafel.stopCount() ? tafel.realtimeCount(tafel.current()) : 0; }
EXPORT(age)       int age_(uint32_t now) { return tafel.stopCount() && tafel.fetchedAt(tafel.current()) ? int(now - tafel.fetchedAt(tafel.current())) : -1; }
EXPORT(dark)      int dark_(uint32_t now, uint32_t ms) { return tafel.brightness(now, ms) == 0; }
EXPORT(button)    void button_(int boot, int lng, uint32_t now, uint32_t ms) {
  if (boot) { if (lng) tafel.bootLong(ms); else tafel.bootShort(now, ms); }
  else if (lng) tafel.keyLong(now, ms);
  else tafel.keyShort(now, ms);
}
EXPORT(pixels)    const uint8_t* pixels_() { return rle; }
// Zeichnet ein Bild und liefert die Länge der Daten bei pixels(). Neue Beispieldaten alle 30 s
EXPORT(render)    int render_(uint32_t now, uint32_t ms) {
  if (tafel.stopCount() && tafel.net.online) {
    const int i = tafel.current();
    if (!tafel.fetchedAt(i) || now - tafel.fetchedAt(i) >= 30 || now < tafel.fetchedAt(i)) {
      const int n = demoDepartures(tafel.stop(i).id, now, deps, MAX_DEPS);
      tafel.setDepartures(tafel.stop(i).id, deps, n, now);
    }
  }
  tafel.render(frame, now, ms);
  return int(rleEncode(frame, tafel.brightness(now, ms) == 0, rle));
}
